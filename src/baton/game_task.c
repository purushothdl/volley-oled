#include "baton.h"
#include "cycles.h"
#include "draw.h"
#include "frame_stats.h"
#include "game_task.h"
#include "input.h"
#include "render.h"
#include "ssd1306.h"
#include "uart.h"
#include "world.h"

/* Baton counts whole ms, so 33, where the loop's 30 Hz timer gives 33.3: this
   version runs 1% faster. */
#define FRAME_MS    33u
#define RETRY_MS    250u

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

/* Returns only when a send fails to start. */
static void play(void)
{
    world_t w;
    input_t in;
    frame_stats_t stats;

    world_init(&w, input_seed());
    frame_stats_clear(&stats);
    uint32_t due = baton_ticks();

    for (;;) {
        uint32_t missed = wait_next_frame(&due);

        uint32_t t0 = cycles_now();             /* Baton keeps the counter running */
        input_read(&in);
        world_update(&w, in.dx, in.fire_pressed);
        render_world(&w);
        if (draw_show_async() != I2C_OK) {
            break;
        }
        frame_stats_add(&stats, cycles_to_us(cycles_since(t0)), missed);

        frame_stats_report(&stats, "baton", &w);
    }
    (void)draw_wait();
}

void game_task(void)
{
    for (;;) {
        i2c_result_t r = ssd1306_init();

        if (r == I2C_OK) {
            play();
            uart_puts("a send did not start, trying the display again\r\n");
        } else {
            uart_puts("display: ");
            uart_puts(i2c_result_name(r));
            uart_puts("\r\n");
        }
        baton_delay(RETRY_MS);                  /* it may still be starting up */
    }
}
