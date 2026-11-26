#include "dds.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

struct frame {
    uint8_t bytes[5];
    unsigned bits;
};

static struct frame frames[6];
static unsigned frame_count;
static unsigned updates;
static uint32_t sdo_word;
static bool selected;
static bool sdio;
static bool sclk;
static bool reset_seen;
static bool reset_complete;
static bool sdio_is_output = true;
static bool bidirectional;
static bool synchronized_read;

void board_dds_pin(enum dds_pin pin, bool high)
{
    switch (pin) {
    case DDS_CS:
        assert(selected == high);
        assert(sclk == (!high && synchronized_read));
        if (high) {
            synchronized_read = false;
            ++frame_count;
        } else {
            assert(frame_count < sizeof frames / sizeof frames[0]);
        }
        selected = !high;
        break;
    case DDS_SDIO:
        assert(selected && !sclk && sdio_is_output);
        sdio = high;
        break;
    case DDS_SCLK:
        assert((selected || synchronized_read) && sclk != high);
        sclk = high;
        if (high && selected) {
            struct frame *frame = &frames[frame_count];
            unsigned byte = frame->bits / 8;
            assert(byte < sizeof frame->bytes);
            frame->bytes[byte] = (frame->bytes[byte] << 1) | sdio;
            ++frame->bits;
        }
        break;
    case DDS_UPDATE:
        assert(!selected);
        if (high) {
            unsigned expected = updates == 0 ? 2 : 2 * updates + 1;
            assert(frame_count == expected + (bidirectional && updates == 1));
            ++updates;
        }
        break;
    case DDS_IOSYNC:
        assert(!selected && !sclk && !synchronized_read);
        synchronized_read = !high;
        break;
    case DDS_RESET:
        assert(!selected && frame_count == 0);
        if (high) {
            reset_seen = true;
        } else {
            reset_complete = reset_seen;
        }
        break;
    }
}

static bool sample_register(uint8_t address, unsigned bits)
{
    struct frame *frame = &frames[frame_count];
    assert(selected && sclk && frame->bytes[0] == address);
    assert(frame->bits >= 9 && frame->bits <= bits + 8);
    return ((sdo_word >> (bits + 8 - frame->bits)) & 1u) != 0;
}

bool board_dds_sdo(void)
{
    assert(!bidirectional && sdio_is_output);
    return sample_register(0x84, 32);
}

bool board_dds_sdio(void)
{
    assert(bidirectional && !sdio_is_output);
    return sample_register(0x85, 16);
}

void board_dds_sdio_output(bool output)
{
    assert(bidirectional && sdio_is_output != output);
    if (output) {
        assert(!selected && !sclk && frame_count == 5);
    } else {
        assert(selected && sclk && frames[frame_count].bits == 8);
    }
    sdio_is_output = output;
}

void board_delay_us(uint32_t micros)
{
    assert(micros > 0);
}

static void expect_frame(unsigned index, uint8_t address, uint32_t value, unsigned bytes)
{
    const struct frame *frame = &frames[index];
    assert(frame->bits == (bytes + 1) * 8);
    assert(frame->bytes[0] == address);
    uint32_t actual = 0;
    for (unsigned index = 1; index <= bytes; ++index) {
        actual = (actual << 8) | frame->bytes[index];
    }
    assert(actual == value);
}

int main(void)
{
    dds_init();
    assert(reset_complete && updates == 1 && frame_count == 2);
    expect_frame(0, 0x00, 0x00000240, 4);
    expect_frame(1, 0x01, 0x1800a7, 3);

    sdo_word = 0x00a3d70a;
    assert(dds_set_tuning_word(0x00a3d70a) == sdo_word);
    expect_frame(2, 0x04, 0x00a3d70a, 4);
    expect_frame(3, 0x84, 0, 4);

    sdo_word = 0x89abcdef;
    assert(dds_set_tuning_word(0x0147ae14) == sdo_word);
    expect_frame(4, 0x04, 0x0147ae14, 4);
    expect_frame(5, 0x84, 0, 4);
    assert(updates == 3 && frame_count == 6 && !selected);
    memset(frames, 0, sizeof frames);
    frame_count = 0;
    updates = 0;
    reset_seen = false;
    reset_complete = false;
    bidirectional = true;
    dds_init_serial(true);
    assert(reset_complete && updates == 1 && frame_count == 2);
    expect_frame(0, 0x00, 0x00000040, 4);
    expect_frame(1, 0x01, 0x1800a7, 3);
    sdo_word = 0x0e00;
    assert(dds_set_dc_phase(0x0e00) == sdo_word);
    expect_frame(2, 0x04, 0, 4);
    expect_frame(3, 0x05, 0x0e00, 2);
    expect_frame(4, 0x85, 0xffff, 2);
    assert(updates == 2 && frame_count == 5 && sdio_is_output && !selected);
    puts("DDS reset, frames, update order, DC phase and SDO/SDIO readback passed.");
}
