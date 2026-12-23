# Volley

A small shooter for a 128x64 OLED, on an STM32F446RE. Enemies fall, you shoot
them with a joystick and a button, and the round ends when one gets through.

It is written from the registers up: the I2C and DMA drivers, the display, the
font and the game. There is no vendor library and no C library, only register
definitions.

[![Volley being played: a thumb on the joystick, a finger on the fire button, enemies falling on the OLED](docs/images/gameplay.jpg)](https://purushoth.pages.dev/posts/volley-oled)

[Watch it being played](https://purushoth.pages.dev/posts/volley-oled) (23 seconds, with sound), at the top of
the post about how it was built.

## How it works

Two builds share the same game (`src/game/`) and drivers (`lib/`):

- **`APP=loop` (default):** a plain superloop driven by `TIM6` at 30 Hz.
  ```
  TIM6, 30 times a second
     |
     v
  read the stick -> update the world -> draw the picture -> start the send -> sleep
     src/input.c     src/game/world.c   src/game/render.c   DMA over I2C
  ```
- **`APP=baton`:** four tasks on [Baton](https://github.com/purushothdl/baton-rtos), a small preemptive kernel I wrote:
  - `input` (priority 3) — reads the stick and debounces the fire button every 5 ms
  - `game` (priority 2) — steps the world every 33 ms and prints stats over UART
  - `display` (priority 1) — renders frames and sends them over I2C DMA (with automatic bus recovery)
  - `sound` (priority 1) — plays beep patterns on the active buzzer for shots, hits and game over

In both:

- **The wire is the limit, not the CPU.** A picture is 1 KB and takes 23.6 ms to
  send at 400 kHz. DMA sends it while the CPU sleeps or draws the next one.
- **Two frames.** The game draws into one while the other is going out, so a
  half-drawn picture never reaches the screen.
- **The rules know nothing about the hardware.** `world.c` gets a direction and
  a fire press, and the same seed and inputs always give the same game.
- **No memory is allocated.** Bullets and enemies live in fixed slots. With all 4
  bullets in the air, the next shot is refused.

## Measured

At `-O2`, 180 MHz, 30 frames a second.

| What | Time |
|---|---|
| One frame on the wire, calculated | 23,577 us |
| One frame sent, CPU waiting | 23,586 us |
| CPU time to start a send by DMA | 228 us, most of it copying the frame |
| CPU work for one frame, playing | about 282 us of a 33,300 us tick |
| CPU work for one frame, GAME OVER panel showing | 424 us |

### The loop against Baton

At 30 steps a second both keep up, and a player sees no difference. Ask for 50
(`FPS=50`) and a step is 20 ms, shorter than the send:

| Asked for 50 steps a second | Plain loop | Baton |
|---|---|---|
| Game steps a second | about 42 | **50** |
| Game steps missed, per 150 done | 27 | **0** |
| Pictures a second | about 42 | about 42 |

In the loop, the screen slows the game. With tasks, it only slows the picture:
the game hands over a copy of its world and never waits for the send.

Measured with the game and display tasks, before the input and sound tasks were
added.

## Hardware

![Volley on the breadboard: the OLED showing GAME OVER, the Nucleo board, the joystick, the fire button and the buzzer](docs/images/volley.jpg)

- NUCLEO-F446RE (STM32F446RE, Cortex-M4F at 180 MHz)
- 0.96 inch 128x64 OLED with an SSD1306, on I2C1 at address 0x3C
- an analogue joystick (KY-023)
- a dedicated tactile push button for fire
- a 2-pin active buzzer (used by `APP=baton`)

| Part | Pin | Nucleo |
|---|---|---|
| OLED | VCC, GND | 3V3, GND |
| | SCL | PB8 (D15) |
| | SDA | PB9 (D14) |
| Joystick | +5V, GND | **3V3**, GND |
| | VRx | PA0 (A0) |
| | VRy | PA1 (A1) |
| Fire button | one leg, opposite leg | PA8 (D7), GND |
| Active buzzer | +, - | PA9 (D8), GND |

The joystick's `+5V` pin goes to 3V3, so its output stays inside the ADC's range.

## Build and run

Needs `arm-none-eabi-gcc`, `probe-rs` and `tio`. Clone with
`--recurse-submodules`, because Baton is a git submodule.

```bash
make flash                  # build and flash the plain loop (OPT=0 to debug)
make APP=baton flash        # build and flash the 4-task Baton version
make monitor                # a line of frame times and scores every 5 seconds
```

Leave the stick alone during reset: its centre is measured then. The fire button
starts a new round after GAME OVER.

## Layout

```
src/game/       the game: rules (world), picture (render), sprites
src/loop/       the plain loop: one tick, one frame
src/baton/      the Baton version: input, game, display and sound tasks
src/input.c     the stick and fire button
src/frame_stats.c   the numbers printed over serial
lib/core/       drivers: clock, I2C (+ bus recovery), DMA, ADC, tick, cycle counter
lib/devices/    the SSD1306 OLED and active buzzer
lib/graphics/   pixels, rectangles, bitmaps, text
board/          startup code, linker script, CMSIS headers
baton/          the kernel (git submodule), used when APP=baton
```
