#ifndef SOUND_TASK_H
#define SOUND_TASK_H

/*
 * The sound task: waits for game events on a queue and plays short beep
 * patterns on the active buzzer. Runs at the same priority as display_task so
 * it never delays input or game steps.
 *
 *   game task  --sound_play(): event id-->  sound task
 */

typedef enum {
    SOUND_SHOT = 0,
    SOUND_HIT,
    SOUND_GAME_OVER,
} sound_t;

/* Before baton_start(). */
void sound_init(void);

void sound_task(void);

/* Queue a sound to play. Never waits; drops the sound if the queue is full. */
void sound_play(sound_t s);

#endif
