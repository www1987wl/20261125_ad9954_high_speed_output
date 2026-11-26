#include "dds.h"

enum { CFR1 = 0x00, CFR2 = 0x01, FTW0 = 0x04, READ = 0x80 };

static void send_byte(uint8_t value)
{
    for (unsigned bit = 0; bit < 8; ++bit) {
        board_dds_pin(DDS_SDIO, (value & 0x80u) != 0);
        board_delay_us(2);
        board_dds_pin(DDS_SCLK, true);
        board_delay_us(2);
        board_dds_pin(DDS_SCLK, false);
        value <<= 1;
    }
}

static void write_register(uint8_t address, uint32_t value, unsigned bytes)
{
    board_dds_pin(DDS_CS, false);
    send_byte(address);
    while (bytes != 0) {
        --bytes;
        send_byte((uint8_t)(value >> (8u * bytes)));
    }
    board_delay_us(2);
    board_dds_pin(DDS_CS, true);
}

static uint32_t read_ftw(void)
{
    uint32_t value = 0;
    board_dds_pin(DDS_CS, false);
    send_byte(READ | FTW0);
    // The final instruction falling edge presents the first data bit on SDO.
    for (unsigned bit = 0; bit < 32; ++bit) {
        board_delay_us(2);
        board_dds_pin(DDS_SCLK, true);
        board_delay_us(2);
        value = (value << 1) | board_dds_sdo();
        board_dds_pin(DDS_SCLK, false);
    }
    board_delay_us(2);
    board_dds_pin(DDS_CS, true);
    return value;
}

static void update(void)
{
    board_dds_pin(DDS_UPDATE, true);
    board_delay_us(10);
    board_dds_pin(DDS_UPDATE, false);
}

void dds_init(void)
{
    board_delay_us(100000);
    board_dds_pin(DDS_RESET, true);
    board_delay_us(10000);
    board_dds_pin(DDS_RESET, false);
    board_delay_us(10000);

    // SDO reads, full DAC scale, comparator powered down.
    write_register(CFR1, 0x00000240, 4);
    // 20 MHz oscillator, 20x PLL, high VCO range, 150 uA charge pump.
    write_register(CFR2, 0x1800a7, 3);
    update();
    board_delay_us(100000);
}

uint32_t dds_set_tuning_word(uint32_t word)
{
    write_register(FTW0, word, 4);
    update();
    return read_ftw();
}
