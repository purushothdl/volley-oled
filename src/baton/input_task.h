#ifndef INPUT_TASK_H
#define INPUT_TASK_H

#include <stdint.h>

/*
 * The input task: reads the stick and button every 5 ms, far more often than
 * the game steps, so a press that starts and ends between two steps still
 * counts. After baton_start() it is the only task that uses the ADC.
 *
 *   input task  --a queue of presses, each with its time-->  game task
 *   input task  --the stick's latest direction----------->   game task
 *
 * A press is an event, so every one is kept. The direction is a state, so only
 * the newest matters.
 */

/* Before baton_start(), after input_init(). */
void input_task_init(void);

void input_task(void);

/* For the game, once a step. Returns 1 if there is a press to use (one per
   step: a second waits for the next), and sets *dx to -1, 0 or +1. Never
   waits. */
int input_take(int *dx);

/* Print the input's line. Call from the task that calls input_take(). Presses
   are since power-up; the wait, from a press to the step that used it, is
   since the last line. */
void input_report(void);

#endif
