#ifndef DDS_H
#define DDS_H

#include <stdbool.h>
#include <stdint.h>

enum dds_pin { DDS_CS, DDS_SCLK, DDS_SDIO, DDS_UPDATE, DDS_RESET, DDS_IOSYNC };

void board_dds_pin(enum dds_pin pin, bool high);
bool board_dds_sdo(void);
bool board_dds_sdio(void);
void board_dds_sdio_output(bool output);
void board_delay_us(uint32_t micros);

void dds_init(void);
void dds_init_serial(bool bidirectional);
uint32_t dds_read_register(uint8_t address, unsigned width);
uint16_t dds_set_dc_phase(uint16_t phase);
uint32_t dds_set_tuning_word(uint32_t word);

uint16_t dds_set_output_id(bool powered_down);

#endif
