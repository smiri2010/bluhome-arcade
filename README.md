# BluHome Arcade

BluHome Arcade is Zephyr firmware for a custom ESP32-C3 SuperMini handheld with a 128 × 64 SSD1306-compatible OLED. It includes ten games, an animated launcher, instructions, pause and replay, difficulty settings, sound and RGB feedback, motion calibration, and persistent high scores.

## Build and flash

Use the existing Zephyr west workspace and an activated Zephyr Python environment. The project targets `esp32c3_devkitm/esp32c3` with the board's 4 MiB flash layout. From this application directory, build the firmware and flash it over USB.

~~~console
west build -b esp32c3_devkitm/esp32c3 -d build-arcade-release .
west flash -d build-arcade-release
~~~

The build creates `build-arcade-release/zephyr/zephyr.bin` and `zephyr.elf`. USB Serial/JTAG provides the Zephyr console. Use a separate build directory for a different configuration.

## Play

The left tactile button is **BACK**. It returns to the previous menu, pauses a game, or resumes from the pause menu. The right tactile button is **ACTION** for selecting items and performing game actions. The OLED places the button hints on the corresponding sides. Navigate the launcher with Left/Right and switch between Games, Records and Settings with Up/Down. Open a game's preview, instructions and gameplay by tapping ACTION at each step.

| Game | Controls |
| --- | --- |
| Circuit Snake | D-pad turns. Collect food and avoid walls and your tail. |
| Orbital Guard | Left/Right moves. Tap or hold ACTION to fire. |
| Stack Shift | Left/Right moves, Down soft-drops, and Up or ACTION rotates. |
| Rebound | Left/Right moves the paddle. ACTION serves. |
| Wing Relay | Tap ACTION to flap through the gates. |
| Tilt Maze | Tilt to roll and hold ACTION to brake. |
| Night Circuit | Left/Right steers. ACTION toggles tilt steering when calibrated. |
| Ridge Runner | Up or ACTION jumps. Hold Down to duck. |
| Vector Rally | Up/Down moves. ACTION serves. The first side to seven points wins. |
| Arrow Echo | Watch the arrows, then enter the sequence with the D-pad. |

**Calibrate motion** from Settings. Tap ACTION with the console held level, then with its right edge lowered, then with its bottom edge lowered. Keep the console still while each progress bar fills. Tilt Maze also offers calibration from its instructions when calibration is required. Night Circuit accepts the D-pad throughout.

Settings and records save in the background after a run, calibration, or leaving Settings. Records are tracked separately for Easy, Normal and Hard. Pause offers Resume, Restart and Quit. In idle menus the OLED dims after 45 seconds and blanks after 90 seconds. The first press wakes the display.

## Hardware

| Function | Assignment |
| --- | --- |
| Up, Down, Left, Right | GPIO20, GPIO7, GPIO10, GPIO4. Active low with pull-ups. |
| BACK (left, firmware `B`) | GPIO8. Normally open switch to GND, active low with internal pull-up. |
| ACTION (right, firmware `A`) | GPIO1. Normally open switch to GND, active low with internal pull-up. |
| I²C | SDA GPIO6, SCL GPIO5, 100 kHz. OLED at 0x3C and MPU6500 at 0x68. |
| Buzzer | GPIO21. Active-high DC pulse envelopes follow the reference test. |
| RGB | Red GPIO0 and blue GPIO3, both active low. Green is disabled. |

The arcade polls buttons every 5 ms during play. BACK and ACTION each require 20 ms of stable sampled input before accepting a press or release. A held button generates one press edge, with separate hold and repeat events for controls that use them. Set `CONFIG_ARCADE_AB_DEBOUNCE_MS` in `prj.conf` to tune the debounce for both firmware builds.

The panel driver sends the SSD1306 startup bytes and delays from the reference test. During play a dedicated worker writes changed OLED columns and interleaves accelerometer reads. The simulation uses a fixed 20 ms step. A full image occupies roughly 97 ms of wire time at 100 kHz, so the visible frame rate depends on the amount of changed artwork. The NVS profile uses four erase sectors at the start of the board's `storage_partition`.

## Diagnostics

Enable the arcade's USB diagnostics to report completed FPS, I²C traffic and errors, input and simulation drops, timing, and Zephyr thread stack usage.

~~~console
west build -b esp32c3_devkitm/esp32c3 -d build-arcade-diag . -- -DCONFIG_ARCADE_DIAGNOSTICS=y
~~~

The reference OLED, button, buzzer, RGB and MPU tests are available as a separate firmware build.

~~~console
west build -b esp32c3_devkitm/esp32c3 -d build-arcade-hardware . -- -DCONFIG_ARCADE_HARDWARE_TEST=y
~~~

The hardware test logs `ACTION: PRESSED`, `ACTION: RELEASED`, and the equivalent messages for BACK. Test both switches individually, then press and hold them together and release each separately. Each button should report one press and one release per actuation.

The [architecture proposal](docs/arcade-design.md) covers the module boundaries, I²C bandwidth calculations, and memory estimates. Open [the OLED mockups](docs/oled-mockups.html) to review the original screen designs.

## Verification

The arcade and hardware-test images build with the workspace's Zephyr 4.4.99 checkout and Zephyr SDK 1.0.1. The arcade linker reports 138,580 bytes of flash and 70,048 bytes in the DRAM region. Both generated devicetrees show active-low inputs with pull-ups for BACK and ACTION. Host input checks passed at 20 ms and 35 ms, covering bounce on presses and releases, simultaneous and staggered presses, and hold and repeat timing.

Earlier host checks exercised all ten games, including pause and reset, a Stack Shift line clear, all four Tilt Maze routes, and Arrow Echo's display confirmation and scoring. The 25 OLED startup bytes match the reference.

Device flashing and on-device checks of the buttons, bus timing, storage, and stack usage are pending.
