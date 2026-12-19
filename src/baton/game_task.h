#ifndef GAME_TASK_H
#define GAME_TASK_H

/*
 * The game task: every 33 ms it reads the input, moves the world on one step
 * and hands the display task a copy. It never waits for the display, and it is
 * the only task that prints.
 *
 * Set up the UART, the input and the display before baton_start().
 */
void game_task(void);

#endif
