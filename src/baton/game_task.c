#include "baton.h"
#include "cycles.h"
#include "display_task.h"
#include "frame_stats.h"
#include "game_task.h"
#include "input.h"
#include "input_task.h"
#include "sound_task.h"
#include "world.h"

/* GAME_FPS comes from the Makefile. Baton counts whole ms, so 30 a second is
   33 ms, where the loop's timer gives 33.3: this version runs 1% faster. */
#define FRAME_MS    (BATON_TICK_HZ / GAME_FPS)

/*
 * Sleep until the next frame is due, and return how many were missed.
 *
 * *due is when the last frame should have started. Frames are due every
 * FRAME_MS from the first one, however long each takes: sleeping a fixed
 * FRAME_MS after the work would add the work to every frame.
 *
 * If the next one is already due, it starts at once. If more than one is, the
 * older ones are dropped and counted, as in the loop.
 */
static uint32_t wait_next_frame(uint32_t *due)
{
    uint32_t since = baton_ticks() - *due;

    if (since < FRAME_MS) {
        *due += FRAME_MS;
        baton_delay(FRAME_MS - since);
        return 0u;
    }
    uint32_t passed = since / FRAME_MS;         /* frames that came due: at least 1 */

    *due += passed * FRAME_MS;
    return passed - 1u;
}

static world_t g_world;                 /* this task's own: the others get copies */

void game_init(void)
{
    world_init(&g_world, input_seed());
}

void game_task(void)
{
    frame_stats_t stats;

    frame_stats_clear(&stats);
    uint32_t due = baton_ticks();

    for (;;) {
        uint32_t missed = wait_next_frame(&due);

        uint32_t t0 = cycles_now();             /* Baton keeps the counter running */
        int dx;
        int fire = input_take(&dx);
        uint32_t prev_shots = g_world.shots;
        uint32_t prev_hits = g_world.hits;
        uint8_t was_over = g_world.over;

        world_update(&g_world, dx, fire);

        if (!was_over && g_world.over) {
            sound_play(SOUND_GAME_OVER);
        } else if (g_world.hits > prev_hits) {
            sound_play(SOUND_HIT);
        } else if (g_world.shots > prev_shots) {
            sound_play(SOUND_SHOT);
        }

        display_show(&g_world);
        frame_stats_add(&stats, cycles_to_us(cycles_since(t0)), missed);

        if (frame_stats_report(&stats, "baton", &g_world)) {
            display_report();
            input_report();
        }
    }
}
