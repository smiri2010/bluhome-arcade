# BluHome Arcade firmware design

The ESP32-C3 handheld runs ten games from a common launcher. The proposed firmware uses a 50 Hz simulation, an independent display and motion worker, and the tested 100 kHz I²C configuration. The gameplay screens use the full 128 × 64 OLED with a small HUD where needed. The companion `oled-mockups.html` shows the proposed launcher and all ten games at native pixel resolution.

## Hardware baseline

| Function | Assignment | Behavior |
| --- | --- | --- |
| Up, Down, Left, Right | GPIO20, GPIO7, GPIO10, GPIO4 | Active low with pull-ups |
| BACK, left tactile button (`B`) | GPIO8 | Normally open to GND, active low with an internal pull-up. Back and pause. |
| ACTION, right tactile button (`A`) | GPIO1 | Normally open to GND, active low with an internal pull-up. Select and action. |
| I²C SDA, SCL | GPIO6, GPIO5 | I²C0 at 100 kHz, open drain |
| OLED | 0x3C | SSD1306-compatible 128 × 64, `OLED_SH1106=0` |
| MPU6500 | 0x68 | Use the existing register configuration and measure orientation during calibration |
| Buzzer | GPIO21 | Active-high drive, `BUZZER_PASSIVE=0` in the tested code |
| Common-anode RGB | Red GPIO0, blue GPIO3 | Active low. Green stays disabled pending identification |

The firmware design carries over the SSD1306 startup command bytes, order, mode, and settling delays from `oled_test()` and the current boot flow. USB Serial/JTAG stays the diagnostics console, with UART0 and SPI2 disabled as in the overlay. The current README describes an older OLED assumption. `test.h` and `i2c_test.c` contain the tested SSD1306 selection. [Reference overlay](../app.overlay) · [GPIO test](../src/gpio_test.c) · [Test configuration](../src/test.h) · [Display and motion test](../src/i2c_test.c)

The buzzer design follows the tested DC drive mode. A sustained tone under the existing 150 ms GPIO-high pulse establishes active behavior. If the bench produces only clicks, identify the part before adding a PWM variant. The sensor’s mounting axes and the assembled bus’s 400 kHz compatibility require bench measurements.

## Software architecture

```mermaid
flowchart TD
    App[Console manager] --> UI[Launcher and UI views]
    App --> Engine[Fixed-step game engine]
    Engine --> Games[Game registry and ten game modules]
    UI --> Graphics[Monochrome graphics and pixel assets]
    Games --> Graphics
    Graphics --> Mailbox[Frame mailbox]
    Inputs[Input debounce and event manager] --> App
    Motion[Calibration and tilt filter] --> Engine
    App --> FX[Audio and RGB managers]
    Engine --> FX
    App --> Save[Profile and high-score manager]
    Save --> Flash[Zephyr NVS and flash map]
    Mailbox --> Worker[I2C service and display flush]
    Worker --> Motion
    Worker --> Drivers[SSD1306 and MPU6500 drivers]
    Inputs --> HAL[Handheld HAL and Devicetree]
    FX --> HAL
    Drivers --> HAL
    HAL --> RTOS[Zephyr GPIO and I2C drivers]
    Flash --> Board[ESP32-C3 and handheld peripherals]
    RTOS --> Board
```

| Module | Responsibility |
| --- | --- |
| Console and UI | Boot animation, carousel and live preview, instructions, pause, restart, results, records and settings. Own focus, transitions and the global BACK action. |
| Game engine | Schedule updates, handle lifecycle, carry deterministic RNG, expose fixed-point physics and collision utilities, and dispatch input and feedback. |
| Game modules | Own rules, state and scene drawing. Return scores and round outcomes through shared types. |
| Graphics and assets | Clipped pixels, lines, outlined and filled rectangles, circles, bitmap blits, invert, alignment, bitmap fonts and scaling. Animate indexed sprite frames and use clipped wipes for UI transitions. |
| Input and motion | Debounce GPIOs and timestamp events. Validate, calibrate and filter motion samples and publish a timestamped tilt snapshot. |
| Audio and RGB | Sequence GPIO-on and GPIO-off segments without blocking. Share effects for boot, navigation, select, shoot, jump, hit, pickup, level clear, game over and high score. Red signals errors or hits, blue signals success, and both mark major milestones. |
| Persistence | Load defaults or validated records at boot, track changes in RAM, and commit outside play. |
| HAL and drivers | Resolve Devicetree resources, initialize hardware, expose GPIO and I²C operations and return error codes. The bus worker owns SSD1306 and MPU6500 transactions. |

### Proposed project layout

```text
esp32c3_mini_game_console/
  CMakeLists.txt, Kconfig, prj.conf, app.overlay, README.md
  docs/                          Design and OLED mockups
  include/                       Shared lifecycle, input and graphics APIs
  src/
    main.c                       Boot and scheduling entry point
    console/                     State machine, views, settings and records
    engine/                      Registry, fixed clock, RNG and collision
    games/                       One C module per game
    graphics/                    Framebuffer, drawing, fonts and sprites
    services/                    Input, motion, audio, RGB and persistence
    hardware/                    Handheld HAL, I²C service and device drivers
```

The game registry carries stable IDs, titles, icons, instructions, supported difficulties, state size and lifecycle operations. A new game adds a module, a registry entry and its build entry. Each run uses one statically allocated, aligned state buffer sized to the largest registered game. Assets are read-only, and queues, entity pools and framebuffers are bounded and statically allocated.

## Console flow and game lifecycle

```mermaid
stateDiagram-v2
    [*] --> Boot
    Boot --> Library
    Library --> Preview: ACTION
    Preview --> Instructions: ACTION
    Instructions --> Playing: ACTION
    Playing --> Paused: BACK
    Paused --> Playing: Resume or Restart
    Paused --> Library: Quit
    Playing --> Results: Win or game over
    Results --> Playing: Replay
    Results --> Records: View record
    Results --> Library: BACK
    Library --> Records: Records shortcut
    Library --> Settings: Settings shortcut
    Settings --> Calibration: Calibrate motion
    Calibration --> Settings: Finish or BACK
    Instructions --> Preview: BACK
    Preview --> Library: BACK
    Records --> Library: BACK
    Settings --> Library: BACK
```

The animated startup assembles the BluHome logo with a short sound. Left and right move the game carousel, and up and down move between Games, Records and Settings. A preview runs a scripted animation using the same game artwork. The instructions view shows the game’s controls and how to pause. OLED footers place BACK on the left and ACTION on the right to match the physical buttons. Pause opens Resume, Restart and Quit, with BACK also resuming. Results animate a short collapse, burst or victory wipe, then offer replay and record details. Each scene boundary consumes the activating edge and waits for release before it can trigger another scene.

`init` acquires a game slot and constructs a run. `handle_input` consumes timestamped events before `update` advances a 20 ms tick. `render` draws a read-only snapshot when display time is available. `pause` freezes simulation and game clocks, `reset` initializes the same game for a new run, and `deinit` releases the slot on exit. The engine bounds recovery to three ticks after a stall, tracks dropped steps, and resets the wall-clock anchor on resume. Movement and collision use integer grid math or Q8.8 coordinates. Ball games resolve collisions along the traveled path or split movement into bounded substeps to prevent tunneling, and local clocks handle gravity, enemy volleys, timers and level progression.

## Game controls and rules

The OLED names below are proposed titles for the requested game types. Each uses original pixel art, layouts, characters and sounds. BACK opens the pause menu during every game.

| Requested game and OLED title | Controls | Rules, progression and records |
| --- | --- | --- |
| Snake · Circuit Snake | D-pad turns | Collect cells to grow and score. Walls or self-contact end the run. Queue up to two turns, reject 180° reversals, and spawn food uniformly over free cells. Speed rises as the circuit fills. Filling the grid wins. |
| Space Invaders · Orbital Guard | Left/right move, ACTION fires or repeats when held | Clear rows of original drone designs. Formations shift, alternate their attack rhythm and descend. Visible enemy shots and invasion damage cost lives. Brief invulnerability and pixel bursts follow hits. New waves change formations and fire rates. |
| Tetris · Stack Shift | Left/right move, down soft drop, up or ACTION rotate | A 10 × 16 well uses seven tetromino shapes, a shuffled bag, small rotation offsets and a next-piece preview. Compact full rows, score multi-line clears, raise the level and speed, and end when a spawn is blocked. |
| Brick Breaker · Rebound | Left/right move, ACTION serves | Clear several authored brick patterns. Paddle offset sets rebound angle. Later layouts introduce tougher bricks and faster movement. Losing a ball costs one life. |
| Flappy Bird · Wing Relay | ACTION flaps | Tap to lift an original winged courier through alternating gate styles. Gravity pulls the courier down between taps. Each cleared gate scores, and the scroll accelerates before the gaps narrow. |
| Tilt Maze · Tilt Maze | Tilt to roll, hold ACTION to brake | Tilt moves a ball through several authored mazes, each with walls, marked traps and a finish flag. Traps return the ball to its checkpoint with a time penalty. Rank by stages cleared and then lowest completion time. |
| Car Racing · Night Circuit | Left/right steer, ACTION toggles optional tilt | Avoid traffic and cones as the road scrolls. D-pad works throughout and overrides tilt while held. Spawn patterns leave at least one reachable lane. Distance scores and speed ramps up within a capped range. |
| Dino Runner · Ridge Runner | Up or ACTION jumps, hold down to duck | An original animated runner clears ground hazards and low fliers. Jump and duck get different silhouettes and hitboxes. Randomized gaps are checked against jump and duck timing as speed rises. |
| Pong · Vector Rally | Up/down moves the left paddle, ACTION serves | Play to seven against an AI paddle. Difficulty changes its reaction delay, movement speed and prediction error. Paddle contact offsets alter the return angle, and the winner gets a results screen. |
| Memory Challenge · Arrow Echo | D-pad repeats the pattern | Watch one arrow at a time, then replay the sequence. One step is added per round up to the bounded buffer limit. Score successful steps plus a capped reaction bonus. Sound and red/blue flashes acknowledge input. Response timing starts when the OLED confirms the input cue. |

Easy, Normal and Hard tune timing or AI in applicable games, with records indexed by stable game and difficulty IDs. Tilt Maze and Night Circuit expose a readable sensor status. With stale or absent motion, Tilt Maze pauses with a retry prompt and Night Circuit continues with the D-pad.

## Scheduling and input flow

| Execution context | Work and handoff |
| --- | --- |
| Main thread | Sample six GPIOs every 5 ms. Consume debounced events before each 20 ms update. Submit scenes at up to 30 Hz when changed. Advance audio and RGB using deadlines. Sleep until the nearest deadline. |
| Lower-priority I²C worker | Own all display and motion transactions. Wake on a frame semaphore or motion deadline. Check for a due motion read between OLED spans. Publish latest tilt and frame completion IDs. |
| Zephyr system workqueue | Run one coalesced NVS job on menu or result boundaries. Receive an immutable snapshot of dirty records and publish completion. Main remains the owner of live settings and scores. |

The GPIO layer normalizes active-low levels before the input service debounces them. The D-pad uses three matching samples. BACK and ACTION each track how long their candidate level has been stable and accept a press or release after `CONFIG_ARCADE_AB_DEBOUNCE_MS` (20 ms by default). The arcade and hardware diagnostic share this code. A debounced press starts the 350 ms hold timer and the 460 ms initial repeat timer. Subsequent repeats are 110 ms apart. The event queue prioritizes press and release edges over repeats, maintains a current held mask, and records drops for diagnostics. Sustained controls read the held mask. Rhythm-sensitive actions use edges. The scheduler serializes gameplay and input on the main thread and uses a short ownership lock for mailbox and snapshot handoffs. I²C transfers run outside the lock.

At 50 Hz, motion samples read six accelerometer bytes beginning at register `0x3B`. A guided board-level and directional tilt sequence estimates the neutral offset, axis mapping and signs. An integer low-pass filter (`filtered += (sample - filtered) / 4`) and a configurable dead zone feed relative tilt. Calibration persists only after enough valid, stable samples. Missing or stale samples clear the steering contribution. The MPU6500 gyro remains available for diagnostics.

## Framebuffer and display refresh

Each 1024-byte buffer contains eight 128-byte pages. Pixel `(x, y)` uses byte `(y >> 3) * 128 + x` and bit `y & 7`, with the least significant bit at the top of the page. For opaque and inverted UI, clip drawing to the destination bounds. Author sprites on the native pixel grid and store sprite frames as packed monochrome bitmaps.

Main draws into one of two static frame slots. The worker owns the in-flight slot while a newer pending slot can be replaced. A third 1024-byte array mirrors successful transfers to the panel. The worker compares each new frame against that array, sends changed column spans only and updates the shadow after each successful span. It merges adjacent spans when doing so costs fewer bytes than opening another transfer. Failed spans remain dirty. Static scenes incur no regular OLED traffic, and the renderer presents composed frames without sending a preliminary blank screen.

For bandwidth planning, the tested page transport sends three single-command transactions and one data write. A full 128-column page costs 139 address, control, command and payload bytes on the wire, with a ninth clock per byte. Batching the three address-setting commands during refresh and keeping the boot command sequence byte-for-byte reduces this to 135 bytes per full page. These estimates exclude start/stop timing, software overhead and clock stretching. [NXP I²C timing and framing](https://www.nxp.com/docs/en/user-guide/UM10204.pdf)

| Display workload | I²C wire time at 100 kHz | I²C wire time at 400 kHz |
| --- | ---: | ---: |
| Existing full frame | 100.08 ms | 25.02 ms |
| Proposed full frame | 97.20 ms | 24.30 ms |
| Two changed pages, 32 columns each | 7.02 ms | 1.76 ms |
| Four changed pages, 64 columns each | 25.56 ms | 6.39 ms |

An accelerometer burst is about 0.81 ms at 100 kHz or 0.20 ms at 400 kHz before overhead. At 100 kHz, plan for 20–30 visible FPS on compact dirty regions and about 8–10 FPS in sustained full-screen scenes. Budget scrolling artwork to hit fewer page columns and schedule bulky wipes sparingly. A clean 400 kHz run could support 20–30 FPS on full frames, with 30 FPS consuming about 73% of the bus for the OLED alone. Qualify Fast-mode separately by inspecting rise time, checking both devices concurrently, and running a sustained mixed-traffic test on USB and battery power. Keep the baseline overlay at 100 kHz until the measurements justify the change.

Arrow Echo holds each show, blank and repeat cue until the worker confirms the displayed frame contains that cue. This prevents a dropped intermediate frame from shortening the memorization interval or starting the reaction clock early. During display recovery, the cue clock waits for a confirmed frame.

## Persistence and recovery

Use Zephyr NVS over the board's internal-flash `storage_partition`. Derive sector geometry from the flash device. The local board DTS assigns a 192 KiB storage partition and a 1.75 MiB image slot. Reserve four erase sectors for arcade records after confirming their size and ownership. Persist a versioned settings record, axis calibration, and one record per game and difficulty. Keep only improved scores or changed settings, and commit after results, settings exit or a successful calibration. Validate complete records on load and use NVS data CRC if the arcade owns an empty or compatible NVS region. A failed write keeps the dirty version in RAM for a later safe retry. [Zephyr NVS](https://docs.zephyrproject.org/latest/services/storage/nvs/nvs.html) · [Zephyr board target](https://docs.zephyrproject.org/latest/boards/espressif/esp32c3_devkitm/doc/index.html)

An I²C error invalidates the relevant device data and schedules a bounded retry without holding up gameplay or input. Rate-limit USB diagnostics and back off after repeated failures. Use the ESP32 I²C driver's bus recovery call, then reinitialize the affected device using the reference sequence. After OLED reinitialization invalidate the shadow and redraw the latest complete scene. During a prolonged display outage, pause active games so the user returns to a visible resume screen. Validate the fault path on the panel because the local driver can wait up to 500 ms for a timed-out transfer operation. [Zephyr I²C API](https://docs.zephyrproject.org/latest/hardware/peripherals/i2c.html)

After inactivity in a menu or pause screen, dim and then blank the OLED, stop animation and motion sampling, and poll GPIOs at a reduced rate. The first press wakes the display and is consumed until release. GPIO interrupts or deeper sleep can be evaluated against wake behavior and battery measurements. Sound is silent and both RGB channels are off during idle.

## Memory and timing budget

| Resource | Initial estimate or target |
| --- | --- |
| Display data | 3072 B for two frame slots and one panel shadow, plus about 160 B for transaction scratch and metadata |
| Game state | At most 3 KiB for the largest game. A packed 30 × 12 Snake occupancy map and a 16-bit coordinate ring use about 765 B before runtime fields. |
| Other arcade state | 2–4 KiB for events, UI, motion, statistics, feedback and save snapshots |
| Thread stacks | Main 4 KiB, I²C worker 2 KiB, system workqueue 2.5 KiB starting estimates, plus Zephyr’s system and interrupt stacks |
| Whole-image RAM and flash | Target ≤96 KiB static RAM including stacks and ≤512 KiB linked image, with roughly 24–48 KiB for game and UI artwork, fonts, levels and tables. Compare the map with linker regions and leave room for stack growth. |
| Application CPU | Budget 0.5 ms per simulation tick and 1 ms per composed frame, or 5.5% of a second at 50 updates and 30 renders. Target under 20% total busy time in normal play, including input and bus-driver overhead. Measure on target. |
| Input latency | With 5 ms polling, estimate 10–15 ms to accept a D-pad edge and 20–25 ms to accept a BACK or ACTION edge at the default setting. The next simulation tick can add up to 20 ms under normal load. Visual response also depends on frame scheduling and when the changed span reaches the panel. |

Log simulation overruns, render time, transmitted bytes and spans, completed-frame rate, queue drops, motion sample age, I²C errors and worst input-to-present latency over USB in diagnostic builds. Use Zephyr thread analysis and map reports to tune stack sizes with margin after extended play and injected I²C errors. On-target measurements are still pending. [Zephyr thread analyzer](https://docs.zephyrproject.org/latest/services/debugging/thread-analyzer.html)

## Implementation milestones

1. **Hardware and build baseline.** Start a clean build for `esp32c3_devkitm/esp32c3`, verify the generated Devicetree and partition table, then bring up display, inputs, buzzer, RGB and motion with USB diagnostics. The existing `build/` cache points to a different source directory and cannot verify this project.
2. **Console platform.** Implement the timing, frame mailbox and OLED refresh, input pipeline, graphics, effects, NVS, animated launcher, all menus and lifecycle. Check an end-to-end run with Circuit Snake, then validate save, pause and restart behavior.
3. **Game library.** Build out the other nine games with original art and level data. Validate boundary conditions, obstacle fairness, scoring and progression, and calibrate input and motion on the handheld.
4. **Verification and package.** Run a clean Zephyr build, review memory and stack headroom, and record the actual device tests available. Deliver the complete project in this workspace and a source ZIP containing source, headers, overlay, Kconfig, CMake, configuration and README with build and flash steps.

Architecture approval covers the 100 kHz baseline, the original game identities and the fixed-step/dirty-span design. The two bench decisions that may change the implementation are passive-buzzer support and a qualified 400 kHz overlay.
