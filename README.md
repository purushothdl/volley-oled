# Volley

A small shooter for a 128x64 OLED, on an STM32F446RE. Enemies fall, you shoot
them with a joystick and a button, and the round ends when one gets through.

It is written from the registers up: the I2C and DMA drivers, the display, the
font and the game. There is no vendor library and no C library, only register
definitions.

## How it works

```
TIM6, 30 times a second
   |
   v
read the stick -> update the world -> draw the picture -> start the send -> sleep
   src/input.c     src/game/world.c   src/game/render.c   DMA over I2C
```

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
| All the CPU work for one game frame | 281 us average, 292 us longest, of a 33,300 us tick |

Those game frames are normal play. The GAME OVER panel draws more.

At 50 frames a second a tick is 20 ms, shorter than the send, so the loop
misses some: 80 of 539 ticks, or about 42 frames a second on the screen.

## Hardware

- NUCLEO-F446RE (STM32F446RE, Cortex-M4F at 180 MHz)
- 0.96 inch 128x64 OLED with an SSD1306, on I2C1 at address 0x3C
- an analogue joystick with a push button

| Part | Pin | Nucleo |
|---|---|---|
| OLED | VCC, GND | 3V3, GND |
| | SCL | PB8 (D15) |
| | SDA | PB9 (D14) |
| Joystick | +5V, GND | **3V3**, GND |
| | VRx | PA0 (A0) |
| | VRy | PA1 (A1) |
| | SW | PA8 (D7) |

The joystick's `+5V` pin goes to 3V3, so its output stays inside the ADC's range.

## Build and run

Needs `arm-none-eabi-gcc`, `probe-rs` and `tio`. Clone with
`--recurse-submodules`, because Baton is a git submodule.

```bash
make flash          # build at -O2 and flash over SWD (OPT=0 to debug)
make monitor        # a line of frame times and scores every 5 seconds
```

Leave the stick alone during reset: its centre is measured then. The fire button
starts a new round after GAME OVER.

## Layout

```
src/game/       the game: rules (world), picture (render), sprites
src/loop/       the plain loop: one tick, one frame
src/input.c     the stick and button
src/frame_stats.c   the numbers printed over serial
lib/core/       drivers: clock, I2C, DMA, ADC, tick, cycle counter
lib/devices/    the SSD1306
lib/graphics/   pixels, rectangles, bitmaps, text
board/          startup code, linker script, CMSIS headers
baton/          the kernel (git submodule), not used by the plain loop
```

Next: the same game as tasks on
[Baton](https://github.com/purushothdl/baton-rtos), a kernel I wrote, to compare
with the plain loop.
