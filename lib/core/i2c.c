#include "stm32f4xx.h"
#include "clock.h"
#include "cycles.h"
#include "i2c.h"
#include "i2c_bus.h"

#define I2C1_AF         4u              /* datasheet Table 11, AF4 column: I2C1/2/3 */
#define SCL_PIN         8u
#define SDA_PIN         9u

#define HZ_PER_MHZ      1000000u
#define NS_PER_US       1000u
#define RISE_SM_NS      1000u           /* largest SCL rise time the I2C spec allows: 100 kHz */
#define RISE_FM_NS      300u            /* and at 400 kHz (also the SSD1306 limit, Table 13-6) */
#define CCR_SM_MIN      4u              /* RM0390 24.6.8: 0x04 is the smallest allowed in Sm */

/* Bounds every wait. One byte at 100 kHz is 90 us; this is a few ms even at
   180 MHz, so it only runs out when something is really wrong. */
#define WAIT_SPINS      200000u

#define FREE_CLOCKS     9u              /* 8 bits and the answer: the most a device can be waiting for */
#define FREE_HALF_US    5u              /* 100 kHz, slow enough for any device */

static uint32_t g_scl_hz;
static uint32_t g_freed;

static void pin_af4_open_drain(uint32_t pin)
{
    uint32_t afr = pin - 8u;            /* PB8..PB15 live in AFR[1] */

    /* Open-drain and AF4 first, while the pin is still an input: switching
       MODER last means the pin never drives high as push-pull. */
    GPIOB->OTYPER |= 1u << pin;
    GPIOB->PUPDR &= ~(3u << (pin * 2u));        /* the module's own pull-ups do the job */
    GPIOB->OSPEEDR &= ~(3u << (pin * 2u));
    GPIOB->OSPEEDR |= 2u << (pin * 2u);
    GPIOB->AFR[1] &= ~(0xFu << (afr * 4u));
    GPIOB->AFR[1] |= I2C1_AF << (afr * 4u);
    GPIOB->MODER &= ~(3u << (pin * 2u));
    GPIOB->MODER |= 2u << (pin * 2u);
}

static void wait_half(void)
{
    for (uint32_t t0 = cycles_now(); cycles_to_us(cycles_since(t0)) < FREE_HALF_US; ) {
    }
}

static void line(uint32_t pin, int high)
{
    GPIOB->BSRR = high ? 1u << pin : 1u << (pin + 16u);
    wait_half();
}

static int sda_is_high(void)
{
    return (GPIOB->IDR & (1u << SDA_PIN)) != 0u;
}

/* A device pulls SDA low to answer a byte, and lets go on the next falling
   edge of SCL. If our chip is reset in between, that edge never comes: the
   device holds SDA, I2C1 sees a busy bus and never sends a clock. Resetting our
   chip again does not help, because the device is not reset with it. So clock
   SCL by hand until SDA goes high, then send a stop. */
static void free_bus(void)
{
    if (sda_is_high()) {
        return;
    }
    for (uint32_t i = 0u; i < FREE_CLOCKS && !sda_is_high(); i++) {
        line(SCL_PIN, 0);
        line(SCL_PIN, 1);
    }
    if (!sda_is_high()) {
        return;                         /* not this fault: a wire or a short */
    }
    line(SCL_PIN, 0);                   /* stop: SDA rises while SCL is high */
    line(SDA_PIN, 0);
    line(SCL_PIN, 1);
    line(SDA_PIN, 1);
    g_freed++;
}

/* Both lines released, driven by us and not by I2C1. */
static void pin_gpio_open_drain(uint32_t pin)
{
    GPIOB->BSRR = 1u << pin;            /* high first, so the switch makes no low pulse */
    GPIOB->OTYPER |= 1u << pin;
    GPIOB->PUPDR &= ~(3u << (pin * 2u));
    GPIOB->MODER &= ~(3u << (pin * 2u));
    GPIOB->MODER |= 1u << (pin * 2u);
}

void i2c_init(uint32_t hz)
{
    uint32_t pclk = clock_pclk1_hz();
    uint32_t mhz = pclk / HZ_PER_MHZ;
    uint32_t ccr;
    uint32_t trise;

    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;

    /* I2C1 may be in the middle of a transfer: this is also the way to recover.
       Clearing PE would let it carry on to the end of that transfer (RM0390
       24.6.1), so take the pins away and hold it in reset until they are back
       and the lines are free. Otherwise it can clock the device once more, or
       come out with BUSY locked. */
    cycles_start();
    pin_gpio_open_drain(SCL_PIN);
    pin_gpio_open_drain(SDA_PIN);
    I2C1->CR1 = I2C_CR1_SWRST;
    wait_half();                        /* the pull-ups need a moment */
    free_bus();
    pin_af4_open_drain(SCL_PIN);
    pin_af4_open_drain(SDA_PIN);
    wait_half();
    I2C1->CR1 = 0u;

    /* FREQ, CCR and TRISE may only change while PE = 0 (RM0390 24.6.8-24.6.9).
       FREQ is PCLK1 in MHz: the block times its setup and hold from it. */
    I2C1->CR2 = mhz << I2C_CR2_FREQ_Pos;

    if (hz > I2C_STANDARD_HZ) {
        /* Fast mode with DUTY = 0: low = 2 x high, so one SCL period is
           3 x CCR PCLK1 cycles. Round CCR up so the rate never goes over:
           45 MHz / (3 x 38) = 394.7 kHz. */
        ccr = (pclk + 3u * hz - 1u) / (3u * hz);
        I2C1->CCR = I2C_CCR_FS | ccr;
        g_scl_hz = pclk / (3u * ccr);
        trise = (mhz * RISE_FM_NS) / NS_PER_US + 1u;    /* 45 x 0.3 = 13.5 -> 13, + 1 */
    } else {
        /* Standard mode: high = low = CCR cycles. 45 MHz / (2 x 225) = 100 kHz. */
        ccr = (pclk + 2u * hz - 1u) / (2u * hz);
        if (ccr < CCR_SM_MIN) {
            ccr = CCR_SM_MIN;
        }
        I2C1->CCR = ccr;
        g_scl_hz = pclk / (2u * ccr);
        trise = (mhz * RISE_SM_NS) / NS_PER_US + 1u;
    }
    /* TRISE: the longest rise time in PCLK1 cycles, plus one (RM0390 24.6.9). */
    I2C1->TRISE = trise;

    I2C1->CR1 = I2C_CR1_PE;
}

uint32_t i2c_freed(void)
{
    return g_freed;
}

uint32_t i2c_scl_hz(void)
{
    return g_scl_hz;
}

/* Waits for any of the bits in mask to be set in SR1. Returns the SR1 value
   it saw, or 0 on timeout. Reading SR1 here is also the first half of the
   clearing sequences for SB and ADDR (RM0390 Figure 275). */
static uint32_t wait_sr1(uint32_t mask)
{
    for (uint32_t i = 0u; i < WAIT_SPINS; i++) {
        uint32_t sr1 = I2C1->SR1;
        if ((sr1 & mask) != 0u) {
            return sr1;
        }
    }
    return 0u;
}

/* Asks for a stop, then waits until the hardware has sent it (it clears
   STOP then), so the next start never lands in the middle of it. */
static void stop(void)
{
    I2C1->CR1 |= I2C_CR1_STOP;
    for (uint32_t i = 0u; i < WAIT_SPINS && (I2C1->CR1 & I2C_CR1_STOP) != 0u; i++) {
    }
}

/* Start and address, up to the device's answer (RM0390 Figure 275, EV5 and
   EV6). */
i2c_result_t i2c_begin(uint8_t addr)
{
    uint32_t sr1;

    if ((I2C1->SR2 & I2C_SR2_BUSY) != 0u) {
        return I2C_BUSY;
    }

    /* EV5: start sent, SB set. Cleared by reading SR1 (done in wait_sr1)
       then writing the address to DR. */
    I2C1->CR1 |= I2C_CR1_START;
    if (wait_sr1(I2C_SR1_SB) == 0u) {
        stop();
        return I2C_TIMEOUT;
    }
    I2C1->DR = (uint32_t)addr << 1;             /* bit 0 = 0: write */

    /* EV6: ADDR means a device pulled SDA low in the ninth clock (ACK).
       AF means nobody did. One of the two always ends the address byte. */
    sr1 = wait_sr1(I2C_SR1_ADDR | I2C_SR1_AF);
    if (sr1 == 0u) {
        stop();
        return I2C_TIMEOUT;
    }
    if ((sr1 & I2C_SR1_AF) != 0u) {
        I2C1->SR1 = ~I2C_SR1_AF;                /* error flags clear by writing 0 */
        stop();
        return I2C_NACK;
    }
    (void)I2C1->SR2;                            /* SR1 then SR2 clears ADDR */
    return I2C_OK;
}

/* One data byte (EV8_1, EV8). TxE means DR is free for the next byte, while
   the one before may still be on the wire; AF means the device refused the
   byte before. */
static i2c_result_t put(uint8_t byte)
{
    uint32_t sr1 = wait_sr1(I2C_SR1_TXE | I2C_SR1_AF);

    if (sr1 == 0u) {
        return I2C_TIMEOUT;
    }
    if ((sr1 & I2C_SR1_AF) != 0u) {
        I2C1->SR1 = ~I2C_SR1_AF;
        return I2C_NACK;
    }
    I2C1->DR = byte;
    return I2C_OK;
}

/* EV8_2: stopping on TxE alone would cut the last byte off. */
i2c_result_t i2c_end(i2c_result_t r)
{
    if (r == I2C_OK) {
        uint32_t sr1 = wait_sr1(I2C_SR1_BTF | I2C_SR1_AF);
        if (sr1 == 0u) {
            r = I2C_TIMEOUT;
        } else if ((sr1 & I2C_SR1_AF) != 0u) {
            I2C1->SR1 = ~I2C_SR1_AF;
            r = I2C_NACK;
        }
    }
    stop();
    return r;
}

i2c_result_t i2c_probe(uint8_t addr)
{
    i2c_result_t r = i2c_begin(addr);

    if (r == I2C_OK) {
        stop();
    }
    return r;
}

i2c_result_t i2c_write(uint8_t addr, uint8_t prefix, const uint8_t *data, uint32_t n)
{
    i2c_result_t r = i2c_begin(addr);

    if (r != I2C_OK) {
        return r;
    }
    r = put(prefix);
    for (uint32_t i = 0u; i < n && r == I2C_OK; i++) {
        r = put(data[i]);
    }
    return i2c_end(r);
}

const char *i2c_result_name(i2c_result_t r)
{
    switch (r) {
    case I2C_OK:      return "ok";
    case I2C_NACK:    return "no answer (NACK)";
    case I2C_TIMEOUT: return "timeout";
    case I2C_BUSY:    return "bus busy";
    case I2C_DMA_ERROR: return "DMA error";
    }
    return "?";
}
