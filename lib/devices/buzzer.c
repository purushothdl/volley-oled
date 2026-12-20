#include "stm32f4xx.h"
#include "buzzer.h"

#define BUZZER_PIN      9u              /* PA9, Arduino D8 (UM1724 Table 19) */

void buzzer_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;

    /* Start silent before enabling output mode so there is no startup chirp. */
    GPIOA->BSRR = 1u << (BUZZER_PIN + 16u);
    GPIOA->OTYPER &= ~(1u << BUZZER_PIN);
    GPIOA->PUPDR &= ~(3u << (BUZZER_PIN * 2u));
    GPIOA->MODER &= ~(3u << (BUZZER_PIN * 2u));
    GPIOA->MODER |= 1u << (BUZZER_PIN * 2u);
}

void buzzer_on(void)
{
    GPIOA->BSRR = 1u << BUZZER_PIN;
}

void buzzer_off(void)
{
    GPIOA->BSRR = 1u << (BUZZER_PIN + 16u);
}
