#ifndef DDS_H
#define DDS_H

#include <stdbool.h>
#include <stdint.h>

enum dds_pin { DDS_CS, DDS_SCLK, DDS_SDIO, DDS_UPDATE, DDS_RESET };

void board_dds_pin(enum dds_pin pin, bool high);
bool board_dds_sdo(void);
void board_delay_us(uint32_t micros);

void dds_init(void);
uint32_t dds_set_tuning_word(uint32_t word);

#endif
