#include "dds.h"

#define REG32(address) (*(volatile uint32_t *)(address))
#define RCC_APB2ENR REG32(0x40021018u)
#define GPIOA 0x40010800u
#define GPIOB 0x40010c00u
#define GPIOC 0x40011000u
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

static void gpio_mode(uint32_t port, unsigned pin, uint32_t mode)
{
    uint32_t shift = (pin % 8u) * 4u;
    volatile uint32_t *config = (volatile uint32_t *)(port + (pin / 8u) * 4u);
    *config = (*config & ~(15u << shift)) | (mode << shift);
}

void board_dds_pin(enum dds_pin pin, bool high)
{
    unsigned bit = pin_numbers[pin];
    REG32(GPIOA + 0x10u) = 1u << (bit + (high ? 0u : 16u));
}

bool board_dds_sdo(void)
{
    return (REG32(GPIOA + 8u) & (1u << DDS_SDO)) != 0;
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

struct smoke_status {
    uint32_t magic;
    uint32_t requested;
    uint32_t readback;
    uint32_t matches;
    uint32_t mismatches;
};

__attribute__((section(".smoke_status")))
volatile struct smoke_status smoke_status;

int main(void)
{
    enum { OUTPUT_2MHZ = 2, INPUT_PULL = 8 };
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

    smoke_status.magic = 0;
    smoke_status.requested = 0;
    smoke_status.readback = 0;
    smoke_status.matches = 0;
    smoke_status.mismatches = 0;
    smoke_status.magic = 0xad995401u;
    dds_init();

    // Round f_out * 2^32 / 400 MHz.
    uint32_t word = 0x00a3d70au;
    for (;;) {
        uint32_t readback = dds_set_tuning_word(word);
        smoke_status.requested = word;
        smoke_status.readback = readback;
        if (readback == word) {
            ++smoke_status.matches;
        } else {
            ++smoke_status.mismatches;
        }
        board_delay_us(2000000u);
        word = word == 0x00a3d70au ? 0x0147ae14u : 0x00a3d70au;
    }
}
