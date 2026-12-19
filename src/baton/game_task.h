#ifndef GAME_TASK_H
#define GAME_TASK_H

/*
 * The whole game as one Baton task: the same frame as src/loop, but the task
 * sleeps in the kernel until the next frame is due, with no timer of its own.
 *
 * Set up the UART, I2C and the input before baton_start(). The task starts the
 * display itself, and tries again if a send fails.
 */
void game_task(void);

#endif
