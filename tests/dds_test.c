#include "dds.h"

#include <assert.h>
#include <stdio.h>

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

void board_dds_pin(enum dds_pin pin, bool high)
{
    switch (pin) {
    case DDS_CS:
        assert(!sclk && selected == high);
        if (high) {
            ++frame_count;
        } else {
            assert(frame_count < sizeof frames / sizeof frames[0]);
        }
        selected = !high;
        break;
    case DDS_SDIO:
        assert(selected && !sclk);
        sdio = high;
        break;
    case DDS_SCLK:
        assert(selected && sclk != high);
        sclk = high;
        if (high) {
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
            assert(frame_count == (updates == 0 ? 2 : 2 * updates + 1));
            ++updates;
        }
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

bool board_dds_sdo(void)
{
    struct frame *frame = &frames[frame_count];
    assert(selected && sclk && frame->bytes[0] == 0x84);
    assert(frame->bits >= 9 && frame->bits <= 40);
    return ((sdo_word >> (40 - frame->bits)) & 1u) != 0;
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
    puts("DDS reset, write frames, update order and readback bit order passed.");
}
