#include "stm32f4xx.h"
#include "baton.h"
#include "clock.h"
#include "display_task.h"
#include "fmt.h"
#include "game_task.h"
#include "i2c.h"
#include "i2c_dma.h"
#include "input.h"
#include "input_task.h"
#include "sound_task.h"
#include "uart.h"

/*
 * Volley on Baton. Four tasks, most important first:
 *   input_task.c      reads the stick and button, every 5 ms
 *   game_task.c       the rules, every 33 ms
 *   display_task.c    draws the world and sends it
 *   sound_task.c      plays buzzer beeps for game events
 *
 * The input is a tiny job that must not be late. The game comes before the
 * display and sound so that its speed never depends on them: a late picture or
 * beep does less harm than a late step.
 *
 * The UART interrupt is more urgent than BATON_IRQ_PRIORITY, which is allowed
 * only because its handler never calls Baton.
 */
#define INPUT_PRIORITY      3u
#define GAME_PRIORITY       2u
#define DISPLAY_PRIORITY    1u
#define SOUND_PRIORITY      1u
#define STACK_WORDS         256u

static uint32_t input_stack[STACK_WORDS] __attribute__((aligned(32)));
static uint32_t game_stack[STACK_WORDS] __attribute__((aligned(32)));
static uint32_t display_stack[STACK_WORDS] __attribute__((aligned(32)));
static uint32_t sound_stack[STACK_WORDS] __attribute__((aligned(32)));

/* Replaces Baton's own, which stops without a word. */
void baton_panic(const char *reason)
{
    __disable_irq();
    uart_drain_polled();
    print_str(fault_putc, "\r\nbaton panic: ");
    print_str(fault_putc, reason);
    print_str(fault_putc, "\r\n");
    for (;;) {
    }
}

/* Wiring: i2c.h, input.h and buzzer.h. Leave the joystick centred at reset. */
int main(void)
{
    clock_init();
    uart_init();
    i2c_init(I2C_FAST_HZ);
    i2c_dma_init();
    input_init();
    input_task_init();
    game_init();
    display_init();
    sound_init();
    uart_puts("\r\nvolley: baton, four tasks\r\n");

    baton_task_create("input", input_task, INPUT_PRIORITY, input_stack, STACK_WORDS);
    baton_task_create("game", game_task, GAME_PRIORITY, game_stack, STACK_WORDS);
    baton_task_create("display", display_task, DISPLAY_PRIORITY, display_stack, STACK_WORDS);
    baton_task_create("sound", sound_task, SOUND_PRIORITY, sound_stack, STACK_WORDS);
    baton_start(clock_sysclk_hz());             /* does not return */
}
