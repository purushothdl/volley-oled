#include "clock.h"
#include "delay.h"
#include "loop.h"
#include "i2c.h"
#include "i2c_dma.h"
#include "input.h"
#include "ssd1306.h"

#define GAME_HZ     30u
#define RETRY_MS    250u

/* Wiring: ssd1306.h and input.h. Leave the joystick centred at reset.
   The fire button starts another round after GAME OVER. */
int main(void)
{
    loop_stats_t stats;
    clock_init();
    i2c_init(I2C_FAST_HZ);
    i2c_dma_init();
    input_init();

    for (;;) {
        if (ssd1306_init() == I2C_OK) {
            loop_run(GAME_HZ, 0, &stats);
        }
        /* Retry if the display was still starting up or a send failed. */
        delay_ms(RETRY_MS);
    }
}
