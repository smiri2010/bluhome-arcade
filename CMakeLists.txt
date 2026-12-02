cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(bluhome_arcade)

target_include_directories(app PRIVATE include)
target_sources(app PRIVATE src/hardware/gpio.c src/services/input.c)

if(CONFIG_ARCADE_HARDWARE_TEST)
  target_sources(app PRIVATE src/hw_test_main.c src/gpio_test.c src/i2c_test.c)
else()
  # Games use one aligned storage slot for their private state structures.
  target_compile_options(app PRIVATE -fno-strict-aliasing)
  target_sources(app PRIVATE
    src/main.c
    src/console/console.c
    src/console/views.c
    src/engine/engine.c
    src/graphics/gfx.c
    src/hardware/devices.c
    src/hardware/bus.c
    src/services/motion.c
    src/services/feedback.c
    src/services/storage.c
    src/games/snake.c
    src/games/orbital.c
    src/games/stack.c
    src/games/rebound.c
    src/games/wing.c
    src/games/maze.c
    src/games/road.c
    src/games/runner.c
    src/games/rally.c
    src/games/echo.c
  )
endif()
