#include "dds.h"

enum { CFR1 = 0x00, CFR2 = 0x01, FTW0 = 0x04, POW0 = 0x05, READ = 0x80 };

static bool use_sdio;

static void send_byte(uint8_t value, bool release_sdio)
{
    for (unsigned bit = 0; bit < 8; ++bit) {
        board_dds_pin(DDS_SDIO, (value & 0x80u) != 0);
        board_delay_us(8);
        board_dds_pin(DDS_SCLK, true);
        board_delay_us(8);
        if (release_sdio && bit == 7) {
            // Release SDIO after the last instruction rising edge, before
            // the first data falling edge can make the DDS drive the line.
            board_dds_sdio_output(false);
        }
        board_dds_pin(DDS_SCLK, false);
        value <<= 1;
    }
}

static void write_register(uint8_t address, uint32_t value, unsigned bytes)
{
    board_dds_pin(DDS_CS, false);
    send_byte(address, false);
    while (bytes != 0) {
        --bytes;
        send_byte((uint8_t)(value >> (8u * bytes)), false);
    }
    board_delay_us(8);
    board_dds_pin(DDS_CS, true);
}

uint32_t dds_read_register(uint8_t address, unsigned width)
{
    uint32_t value = 0;
    // Resynchronize the serial port and use the clock-high framing
    // shown for bidirectional reads in the AD9954 data sheet.
    board_dds_pin(DDS_IOSYNC, true);
    board_delay_us(20);
    board_dds_pin(DDS_IOSYNC, false);
    board_delay_us(20);
    board_dds_pin(DDS_SCLK, true);
    board_dds_pin(DDS_CS, false);
    board_delay_us(20);
    board_dds_pin(DDS_SCLK, false);
    send_byte(READ | address, use_sdio);
    // The final instruction falling edge presents the first data bit on SDO.
    for (unsigned bit = 0; bit < 8u * width; ++bit) {
        board_delay_us(8);
        board_dds_pin(DDS_SCLK, true);
        board_delay_us(8);
        value = (value << 1) | (use_sdio ? board_dds_sdio() : board_dds_sdo());
        if (bit + 1 < 8u * width) {
            board_dds_pin(DDS_SCLK, false);
        }
    }
    board_delay_us(8);
    // Deselect with SCLK high, as shown in the clock-high read timing.
    board_dds_pin(DDS_CS, true);
    board_delay_us(8);
    board_dds_pin(DDS_SCLK, false);
    if (use_sdio) {
        board_dds_sdio_output(true);
    }
    return value;
}

static void update(void)
{
    board_dds_pin(DDS_UPDATE, true);
    board_delay_us(100000);
    board_dds_pin(DDS_UPDATE, false);
}

void dds_init(void)
{
    dds_init_serial(false);
}

void dds_init_serial(bool bidirectional)
{
    use_sdio = bidirectional;
    board_delay_us(100000);
    board_dds_pin(DDS_RESET, true);
    board_delay_us(10000);
    board_dds_pin(DDS_RESET, false);
    board_delay_us(10000);

    // SDO reads, full DAC scale, comparator powered down.
    write_register(CFR1, bidirectional ? 0x00000040 : 0x00000240, 4);
    // Use the external 20 MHz oscillator directly during this DC diagnostic.
    write_register(CFR2, 0x180000, 3);
    update();
    board_delay_us(100000);
}

uint32_t dds_set_tuning_word(uint32_t word)
{
    write_register(FTW0, word, 4);
    update();
    return dds_read_register(FTW0, 4);
}

uint16_t dds_set_dc_phase(uint16_t phase)
{
    write_register(FTW0, 0, 4);
    write_register(POW0, phase, 2);
    update();
    return (uint16_t)dds_read_register(POW0, 2);
}

volatile uint32_t latch_test[9];

uint16_t dds_set_output_id(bool powered_down)
{
    uint32_t cfr1 = use_sdio ? 0x40u : 0x240u;
    latch_test[0] = dds_read_register(CFR1, 4);
    latch_test[1] = dds_read_register(POW0, 2);
    write_register(CFR1, cfr1 | (powered_down ? 0x20u : 0u), 4);
    write_register(FTW0, 0, 4);
    write_register(POW0, 0x0b80, 2);
    latch_test[2] = dds_read_register(CFR1, 4);
    latch_test[3] = dds_read_register(POW0, 2);
    board_dds_pin(DDS_UPDATE, true);
    latch_test[4] = *(volatile uint32_t *)0x40010808u;
    board_delay_us(100000);
    latch_test[5] = dds_read_register(CFR1, 4);
    latch_test[6] = dds_read_register(POW0, 2);
    board_dds_pin(DDS_UPDATE, false);
    latch_test[7] = *(volatile uint32_t *)0x40010808u;
    latch_test[8] = 0xad9954a1u;
    return (uint16_t)dds_read_register(POW0, 2);
}
