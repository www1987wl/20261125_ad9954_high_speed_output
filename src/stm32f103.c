#include "dds.h"
#include "board.h"

#define RCC_APB2ENR REG32(0x40021018u)
#define SYST_CSR REG32(0xe000e010u)
#define SYST_RVR REG32(0xe000e014u)
#define SYST_CVR REG32(0xe000e018u)

enum { DDS_SDO = 8 };

static const uint8_t pin_numbers[] = {
    [DDS_CS] = 3,
    [DDS_SCLK] = 4,
    [DDS_SDIO] = 5,
    [DDS_RESET] = 6,
    [DDS_UPDATE] = 7,
};

void gpio_mode(uint32_t port, unsigned pin, uint32_t mode)
{
    uint32_t shift = (pin % 8u) * 4u;
    volatile uint32_t *config = (volatile uint32_t *)(port + (pin / 8u) * 4u);
    *config = (*config & ~(15u << shift)) | (mode << shift);
}

void board_dds_pin(enum dds_pin pin, bool high)
{
    if (pin == DDS_IOSYNC) {
        gpio_write(GPIOB, 1, high);
    } else {
        gpio_write(GPIOA, pin_numbers[pin], high);
    }
}

bool board_dds_sdo(void)
{
    return gpio_read(GPIOA, DDS_SDO);
}

void board_delay_us(uint32_t micros)
{
    // Reset clock: 8 MHz HSI. Each caller requests at most 2 million us.
    SYST_RVR = micros * 8u - 1u;
    SYST_CVR = 0;
    SYST_CSR = 5;
    while ((SYST_CSR & (1u << 16)) == 0) {}
    SYST_CSR = 0;
}

bool board_dds_sdio(void)
{
    return gpio_read(GPIOA, pin_numbers[DDS_SDIO]);
}

void board_dds_sdio_output(bool output)
{
    gpio_mode(GPIOA, pin_numbers[DDS_SDIO], output ? OUTPUT_2MHZ : INPUT_FLOAT);
}

void board_init(void)
{
    RCC_APB2ENR |= (1u << 2) | (1u << 3) | (1u << 4);
    (void)RCC_APB2ENR;
    // Preload output values before switching the pins out of input mode.
    REG32(GPIOA + 0x10u) = (1u << 3) | (0x1f4u << 16);
    REG32(GPIOB + 0x10u) = ((1u << 0) | (1u << 1) | (1u << 10)) << 16;
    REG32(GPIOC + 0x10u) = 1u << 16;
    for (unsigned pin = 2; pin <= 7; ++pin) {
        gpio_mode(GPIOA, pin, OUTPUT_2MHZ);
    }
    gpio_mode(GPIOA, DDS_SDO, INPUT_PULL);
    gpio_mode(GPIOB, 0, OUTPUT_2MHZ);   // PWRDWNCTL
    gpio_mode(GPIOB, 1, OUTPUT_2MHZ);   // IOSYNC
    gpio_mode(GPIOB, 10, OUTPUT_2MHZ);  // PS0; PA2 is PS1
    gpio_mode(GPIOC, 0, OUTPUT_2MHZ);   // OSK
}
