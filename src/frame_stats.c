#include "fmt.h"
#include "frame_stats.h"
#include "uart.h"

void frame_stats_clear(frame_stats_t *s)
{
    s->frames = 0u;
    s->missed = 0u;
    s->work_total_us = 0u;
    s->work_max_us = 0u;
}

void frame_stats_add(frame_stats_t *s, uint32_t work_us, uint32_t missed)
{
    s->frames++;
    s->missed += missed;
    s->work_total_us += work_us;
    if (work_us > s->work_max_us) {
        s->work_max_us = work_us;
    }
}

static void item(const char *label, uint32_t n)
{
    uart_puts(label);
    print_dec32(uart_putc, n);
}

void frame_stats_print(const frame_stats_t *s, const char *name)
{
    uart_puts(name);
    item(": frames ", s->frames);
    item("  missed ", s->missed);
    item("  work us avg ", s->frames != 0u ? s->work_total_us / s->frames : 0u);
    item(" max ", s->work_max_us);
}

int frame_stats_report(frame_stats_t *s, const char *version, const world_t *w)
{
    if (s->frames < STATS_EVERY) {
        return 0;
    }
    frame_stats_print(s, version);
    item(" | shots ", w->shots);
    item("  hits ", w->hits);
    item("  refused ", w->refused);
    item("  lost ", w->rounds);
    item("  best ", w->best);
    uart_puts("\r\n");
    frame_stats_clear(s);
    return 1;
}
