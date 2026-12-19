#include "baton.h"
#include "baton_queue.h"
#include "baton_sem.h"
#include "cycles.h"
#include "display_task.h"
#include "draw.h"
#include "fmt.h"
#include "frame_stats.h"
#include "i2c_dma.h"
#include "render.h"
#include "ssd1306.h"
#include "uart.h"

#define RETRY_MS    250u
#define SEND_MAX_MS 100u                /* a send takes 24: past this, the interrupt is not coming */

static world_t g_slot;                  /* the queue's storage: one world */
static baton_queue_t g_worlds;
static baton_sem_t g_sent;

/* Written by the display task, read and cleared by the one that reports. */
static frame_stats_t g_stats;
static i2c_result_t g_error;            /* the last failure since the last report */

static uint32_t g_skipped;              /* only the task that calls display_show() */

/* From the DMA interrupt. */
static void send_ended(void)
{
    baton_sem_give(&g_sent);
}

void display_init(void)
{
    baton_queue_init(&g_worlds, &g_slot, sizeof g_slot, 1u);
    baton_sem_init(&g_sent);
    frame_stats_clear(&g_stats);
    g_error = I2C_OK;
    i2c_dma_on_done(send_ended, BATON_IRQ_PRIORITY);
}

void display_show(const world_t *w)
{
    static world_t old;                 /* thrown away */

    if (baton_queue_receive(&g_worlds, &old, 0u) == BATON_OK) {
        g_skipped++;
    }
    (void)baton_queue_send(&g_worlds, w, 0u);   /* there is room: we are the only sender */
}

void display_report(void)
{
    uint32_t m = baton_enter_critical();
    frame_stats_t s = g_stats;
    i2c_result_t error = g_error;

    frame_stats_clear(&g_stats);
    g_error = I2C_OK;
    baton_exit_critical(m);

    s.missed = g_skipped;
    g_skipped = 0u;
    frame_stats_print(&s, "  display");
    if (error != I2C_OK) {
        uart_puts("  error ");
        uart_puts(i2c_result_name(error));
    }
    if (i2c_freed() != 0u) {
        uart_puts("  bus freed ");
        print_dec32(uart_putc, i2c_freed());
    }
    uart_puts("\r\n");
}

/* One picture, from the world to the last byte on the wire. */
static i2c_result_t show_next(void)
{
    world_t w;

    (void)baton_queue_receive(&g_worlds, &w, BATON_WAIT_FOREVER);

    (void)baton_sem_take(&g_sent, 0u);  /* a give left by a send we gave up on */

    uint32_t t0 = cycles_now();
    render_world(&w);
    i2c_result_t r = draw_show_async();
    uint32_t work = cycles_to_us(cycles_since(t0));

    if (r != I2C_OK) {
        return r;                       /* it did not start, so no interrupt will come */
    }

    uint32_t m = baton_enter_critical();
    frame_stats_add(&g_stats, work, 0u);
    baton_exit_critical(m);

    if (baton_sem_take(&g_sent, SEND_MAX_MS) != BATON_OK) {
        return I2C_BUSY;
    }
    return i2c_dma_result();
}

void display_task(void)
{
    for (;;) {
        i2c_result_t r = ssd1306_init();

        while (r == I2C_OK) {
            r = show_next();
        }
        uint32_t m = baton_enter_critical();
        g_error = r;
        baton_exit_critical(m);
        baton_delay(RETRY_MS);          /* it may still be starting up */
        i2c_dma_recover(I2C_FAST_HZ);   /* or the bus may be stuck */
    }
}
