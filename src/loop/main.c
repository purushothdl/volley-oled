#include "clock.h"
#include "delay.h"
#include "i2c.h"
#include "i2c_dma.h"
#include "input.h"
#include "loop.h"
#include "ssd1306.h"
#include "uart.h"

#define GAME_HZ     30u
#define RETRY_MS    250u

/* Wiring: i2c.h and input.h. Leave the joystick centred at reset.
   The fire button starts another round after GAME OVER. */
int main(void)
{
    clock_init();
    uart_init();
    i2c_init(I2C_FAST_HZ);
    i2c_dma_init();
    input_init();
    uart_puts("\r\nvolley: plain loop\r\n");

    for (;;) {
        i2c_result_t r = ssd1306_init();

        if (r == I2C_OK) {
            loop_run(GAME_HZ);
            uart_puts("a send did not start, trying the display again\r\n");
        } else {
            uart_puts("display: ");
            uart_puts(i2c_result_name(r));
            uart_puts("\r\n");
        }
        delay_ms(RETRY_MS);             /* it may still be starting up */
    }
}
