#include "baton.h"
#include "baton_queue.h"
#include "fmt.h"
#include "input.h"
#include "input_task.h"
#include "uart.h"

#define READ_MS         5u
#define RELEASE_READS   3u      /* 15 ms up before the next press counts: contacts bounce */
#define PRESSES_MAX     8u      /* more than can be pressed in one step */

static uint32_t g_times[PRESSES_MAX];   /* the queue's storage: the tick of each press */
static baton_queue_t g_presses;
static volatile int8_t g_dx;            /* one byte, so it is never half-written */

/* Only the task that calls input_take(). */
static uint32_t g_taken;
static uint32_t g_step_would_see;       /* presses that reading once a step would have seen */
static uint8_t g_held_last_step;
static uint32_t g_waits, g_wait_total, g_wait_max;

void input_task_init(void)
{
    baton_queue_init(&g_presses, g_times, sizeof g_times[0], PRESSES_MAX);
}

/* 1 when a press starts. It counts at the first read, so nothing is added to
   its delay; the bounce is kept out by what it takes to count as released. */
static int press_started(int held)
{
    static uint8_t down;
    static uint8_t up_reads;

    if (held) {
        up_reads = 0u;
        if (down) {
            return 0;
        }
        down = 1u;
        return 1;
    }
    if (down && ++up_reads >= RELEASE_READS) {
        down = 0u;
        up_reads = 0u;
    }
    return 0;
}

void input_task(void)
{
    input_t in;

    for (;;) {
        input_read(&in);
        g_dx = in.dx;
        if (press_started(in.fire)) {
            uint32_t now = baton_ticks();

            (void)baton_queue_send(&g_presses, &now, 0u);
        }
        baton_delay(READ_MS);           /* the work is a few us, so this stays in step */
    }
}

int input_take(int *dx)
{
    /* What the plain loop does, only counted: look at the button now. */
    uint8_t held = input_fire_held() ? 1u : 0u;

    if (held && !g_held_last_step) {
        g_step_would_see++;
    }
    g_held_last_step = held;

    *dx = g_dx;

    uint32_t pressed_at;
    if (baton_queue_receive(&g_presses, &pressed_at, 0u) != BATON_OK) {
        return 0;
    }
    uint32_t wait = baton_ticks() - pressed_at;

    g_taken++;
    g_waits++;
    g_wait_total += wait;
    if (wait > g_wait_max) {
        g_wait_max = wait;
    }
    return 1;
}

static void item(const char *label, uint32_t n)
{
    uart_puts(label);
    print_dec32(uart_putc, n);
}

void input_report(void)
{
    item("  input: presses ", g_taken);
    item("  once a step would see ", g_step_would_see);
    item("  wait ms avg ", g_waits != 0u ? g_wait_total / g_waits : 0u);
    item(" max ", g_wait_max);
    uart_puts("\r\n");
    g_waits = 0u;
    g_wait_total = 0u;
    g_wait_max = 0u;
}
