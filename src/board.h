#ifndef BOARD_H
#define BOARD_H

#include <stdint.h>
#include <stdbool.h>

#define REG32(address) (*(volatile uint32_t *)(address))
#define GPIOA 0x40010800u
#define GPIOB 0x40010c00u
#define GPIOC 0x40011000u

enum { OUTPUT_2MHZ = 2, INPUT_FLOAT = 4, INPUT_PULL = 8 };

void board_init(void);
void gpio_mode(uint32_t port, unsigned pin, uint32_t mode);

static inline void gpio_write(uint32_t port, unsigned pin, bool high)
{
    REG32(port + 0x10u) = 1u << (pin + (high ? 0u : 16u));
}

static inline bool gpio_read(uint32_t port, unsigned pin)
{
    return (REG32(port + 8u) & (1u << pin)) != 0;
}

#endif
