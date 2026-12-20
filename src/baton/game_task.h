#ifndef GAME_TASK_H
#define GAME_TASK_H

/*
 * The game task: every 33 ms it takes what the input task has read, moves the
 * world on one step, queues any sound events, and hands the display task a
 * copy. It never waits for any of them, and it is the only task that prints.
 */

/* Before baton_start(), after input_init(). It reads the stick for the random
   seed: once the tasks run, only the input task may. */
void game_init(void);

void game_task(void);

#endif
