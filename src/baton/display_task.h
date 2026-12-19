#ifndef DISPLAY_TASK_H
#define DISPLAY_TASK_H

#include "world.h"

/*
 * The display task: takes a copy of the world, draws it, starts the send, and
 * sleeps until the DMA interrupt says it is out. The only task that touches
 * the display or the frame.
 *
 *   game task  --display_show(): a copy of the world-->  display task
 *   DMA interrupt  --semaphore: the send has ended-->    display task
 *
 * The copy waits in a queue with room for one. If the display has not taken the
 * last one yet, the new one replaces it: a skipped picture, never an old one.
 * If the display fails, the task keeps trying to start it again and the game
 * carries on without it.
 */

/* Before baton_start(), after i2c_dma_init(). */
void display_init(void);

void display_task(void);

/* Hand over a picture to draw. Never waits. Call from one task only. */
void display_show(const world_t *w);

/* Print the display's line and start its counts again. "missed" is pictures
   skipped. Call from the task that calls display_show(): only one task may
   print, because the UART's ring takes one writer. */
void display_report(void);

#endif
