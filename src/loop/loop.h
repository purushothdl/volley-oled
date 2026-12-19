#ifndef LOOP_H
#define LOOP_H

#include <stdint.h>

/*
 * The game as a plain loop, on a fixed tick (lib/core/tick.h). Every tick:
 *
 *   wait for the tick -> read input -> update the world -> draw -> send
 *
 * The world moves a fixed amount per tick, so its speed is the tick rate,
 * not how fast frames can go out. A frame must finish (including waiting
 * for the last one to leave the wire) inside one tick, or ticks are missed:
 * at 400 kHz a send takes 23.6 ms, so up to about 42 Hz fits.
 *
 * Set up the UART, the display and the input first. Returns only when a send
 * fails to start.
 */
void loop_run(uint32_t hz);

#endif
