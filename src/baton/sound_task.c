#include <stdint.h>
#include "baton.h"
#include "baton_queue.h"
#include "buzzer.h"
#include "sound_task.h"

#define SOUNDS_MAX      4u

static uint8_t g_buf[SOUNDS_MAX];
static baton_queue_t g_sounds;

void sound_init(void)
{
    buzzer_init();
    baton_queue_init(&g_sounds, g_buf, sizeof g_buf[0], SOUNDS_MAX);
}

void sound_play(sound_t s)
{
    uint8_t id = (uint8_t)s;

    (void)baton_queue_send(&g_sounds, &id, 0u);
}

static void beep(uint32_t on_ms, uint32_t off_ms)
{
    buzzer_on();
    baton_delay(on_ms);
    buzzer_off();
    if (off_ms != 0u) {
        baton_delay(off_ms);
    }
}

void sound_task(void)
{
    for (;;) {
        uint8_t id;

        if (baton_queue_receive(&g_sounds, &id, BATON_WAIT_FOREVER) != BATON_OK) {
            continue;
        }
        switch ((sound_t)id) {
        case SOUND_SHOT:
            beep(15u, 10u);
            break;
        case SOUND_HIT:
            beep(25u, 25u);
            beep(45u, 15u);
            break;
        case SOUND_GAME_OVER:
            beep(120u, 60u);
            beep(120u, 60u);
            beep(300u, 20u);
            break;
        }
    }
}
