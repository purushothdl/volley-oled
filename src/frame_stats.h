#ifndef FRAME_STATS_H
#define FRAME_STATS_H

#include <stdint.h>
#include "world.h"

/*
 * How well the frames are keeping up, printed over serial every 150 frames.
 * Every version of the game measures and prints the same things, so the lines
 * can be compared.
 *
 *   loop: frames 150  missed 0  work us avg 281 max 292 | shots 3  hits 2 ...
 *
 * The timing is for the frames since the last line. The game totals are since
 * power-up.
 */
#define STATS_EVERY     150u            /* frames: 5 s at 30 a second */

typedef struct {
    uint32_t frames;
    uint32_t missed;                    /* frames that should have started and did not */
    uint32_t work_total_us;             /* CPU work, from waking up to the send started */
    uint32_t work_max_us;
} frame_stats_t;

void frame_stats_clear(frame_stats_t *s);

/* Count one finished frame. missed = how many were skipped just before it. */
void frame_stats_add(frame_stats_t *s, uint32_t work_us, uint32_t missed);

/* "name: frames 150  missed 0  work us avg 281 max 292", with no line end. */
void frame_stats_print(const frame_stats_t *s, const char *name);

/* After STATS_EVERY frames: print one line and start again. Otherwise it does
   nothing. Returns 1 if it printed. Call it outside the timed part. The line
   fits in the UART's ring, so this only queues it. */
int frame_stats_report(frame_stats_t *s, const char *version, const world_t *w);

#endif
