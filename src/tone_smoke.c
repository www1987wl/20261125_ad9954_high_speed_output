#include "board.h"
#include "dds.h"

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
    board_init();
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
