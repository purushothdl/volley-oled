#include "cycles.h"
#include "draw.h"
#include "frame_stats.h"
#include "input.h"
#include "loop.h"
#include "render.h"
#include "tick.h"
#include "world.h"

void loop_run(uint32_t hz)
{
    world_t w;
    input_t in;
    frame_stats_t stats;

    world_init(&w, input_seed());
    frame_stats_clear(&stats);
    cycles_start();
    tick_start(hz);
    uint32_t last = tick_now();

    for (;;) {
        /* More than one step since the last tick means we were late. */
        uint32_t now = tick_wait_after(last);
        uint32_t missed = now - last - 1u;
        last = now;

        uint32_t t0 = cycles_now();
        input_read(&in);
        world_update(&w, in.dx, in.fire_pressed);
        render_world(&w);
        if (draw_show_async() != I2C_OK) {
            break;
        }
        frame_stats_add(&stats, cycles_to_us(cycles_since(t0)), missed);

        (void)frame_stats_report(&stats, "loop", &w);
    }
    tick_stop();
    (void)draw_wait();
}
