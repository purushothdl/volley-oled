#include "stm32f4xx.h"
#include "baton.h"
#include "clock.h"
#include "fmt.h"
#include "game_task.h"
#include "i2c.h"
#include "i2c_dma.h"
#include "input.h"
#include "uart.h"

/*
 * Volley on Baton. One task for now: game_task.c.
 *
 * The UART and I2C interrupts are more urgent than BATON_IRQ_PRIORITY, which
 * is allowed only because their handlers never call Baton.
 */
#define GAME_PRIORITY   1u
#define STACK_WORDS     256u

static uint32_t game_stack[STACK_WORDS] __attribute__((aligned(32)));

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

/* Wiring: i2c.h and input.h. Leave the joystick centred at reset. */
int main(void)
{
    clock_init();
    uart_init();
    i2c_init(I2C_FAST_HZ);
    i2c_dma_init();
    input_init();
    uart_puts("\r\nvolley: baton, one task\r\n");

    baton_task_create("game", game_task, GAME_PRIORITY, game_stack, STACK_WORDS);
    baton_start(clock_sysclk_hz());             /* does not return */
}
