#include "platform.h"

#include <errno.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/kvss/nvs.h>
#include <zephyr/kernel.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/printk.h>

#define PROFILE_ID 0x4248
#define PROFILE_V1 0x42484101U
#define SECTORS 4

struct stored_profile {
    uint32_t version;
    struct profile settings;
};

static struct nvs_fs fs;
static struct stored_profile snapshot;
static struct k_spinlock lock;
static uint32_t generation, written, writing, retry_at;
static bool mounted, busy;

static void flush_profile(struct k_work *work);
K_WORK_DEFINE(save_work, flush_profile);

static bool valid_calibration(const struct calibration *c)
{
    return c->valid == 1 && c->axis_x < 3 && c->axis_y < 3 && c->axis_x != c->axis_y &&
           (c->sign_x == 1 || c->sign_x == -1) && (c->sign_y == 1 || c->sign_y == -1);
}

int storage_load(struct profile *profile)
{
    *profile = (struct profile){ .sound = 1, .difficulty = NORMAL };
    const struct flash_area *area;
    int ret = flash_area_open(PARTITION_ID(storage_partition), &area);
    if (ret) {
        return ret;
    }
    fs.flash_device = flash_area_get_device(area);
    fs.offset = area->fa_off;
    struct flash_pages_info page;
    ret = flash_area_device_is_ready(area)
        ? flash_get_page_info_by_offs(fs.flash_device, fs.offset, &page) : -ENODEV;
    if (!ret && (page.start_offset != fs.offset || page.size * SECTORS > area->fa_size)) {
        ret = -EINVAL;
    }
    if (!ret) {
        fs.sector_size = page.size;
        fs.sector_count = SECTORS;
        ret = nvs_mount(&fs);
    }
    flash_area_close(area);
    if (ret) {
        return ret;
    }
    mounted = true;
    struct stored_profile data;
    ret = nvs_read(&fs, PROFILE_ID, &data, sizeof(data));
    if (ret == -ENOENT) {
        return 0;
    }
    if (ret != (int)sizeof(data) || data.version != PROFILE_V1) {
        return ret < 0 ? ret : -EINVAL;
    }
    *profile = data.settings;
    if (!valid_calibration(&profile->calibration)) {
        profile->calibration = (struct calibration){0};
    }
    if (profile->difficulty >= DIFFICULTY_COUNT) {
        profile->difficulty = NORMAL;
    }
    profile->racing_tilt = !!profile->racing_tilt;
    profile->sound = !!profile->sound;
    return 0;
}

void storage_changed(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    ++generation;
    k_spin_unlock(&lock, key);
}

bool storage_pending(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    bool pending = mounted && generation != written;
    k_spin_unlock(&lock, key);
    return pending;
}

bool storage_busy(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    bool active = busy;
    k_spin_unlock(&lock, key);
    return active;
}

static void flush_profile(struct k_work *work)
{
    (void)work;
    int ret = nvs_write(&fs, PROFILE_ID, &snapshot, sizeof(snapshot));
    uint32_t now = k_uptime_get_32();
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (ret >= 0) {
        written = writing;
        retry_at = now + 500;
    } else {
        retry_at = now + 5000;
    }
    busy = false;
    k_spin_unlock(&lock, key);
    if (ret < 0) {
        printk("Arcade NVS save: %d\n", ret);
    }
}

void storage_service(const struct profile *profile, uint32_t now)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    bool queue = mounted && !busy && generation != written && (int32_t)(now - retry_at) >= 0;
    if (queue) {
        busy = true;
        writing = generation;
        snapshot = (struct stored_profile){ .version = PROFILE_V1, .settings = *profile };
    }
    k_spin_unlock(&lock, key);
    if (queue && k_work_submit(&save_work) < 0) {
        key = k_spin_lock(&lock);
        busy = false;
        retry_at = now + 5000;
        k_spin_unlock(&lock, key);
    }
}
