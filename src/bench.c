#include "board.h"
#include "dds.h"

enum {
    LCD_CS = 5, LCD_RESET = 6, LCD_DATA = 7, LCD_CLOCK = 8, LCD_MOSI = 9,
    KEY_PAGE = 11, KEY_LEVEL = 12,
    DDS_CFR1 = 0, DDS_CFR2 = 1, DDS_FTW0 = 4, DDS_POW0 = 5,
    DDS_CLOCK_CONFIG = 0x1800a7,
};

struct bench_status {
    uint32_t magic;
    uint32_t cfr2_sdio;
    uint32_t cfr2_sdo;
    uint32_t phase_expected;
    uint32_t phase_received;
    uint32_t page;
    uint32_t level;
    uint32_t page_presses;
    uint32_t level_presses;
    uint32_t checks;
    uint32_t pass;
    uint32_t live_cfr1;
    uint32_t live_cfr2;
    uint32_t live_ftw;
    uint32_t failures;
};

__attribute__((section(".smoke_status")))
volatile struct bench_status bench_status;

static const uint8_t letters[26][5] = {
    {0x7e,0x11,0x11,0x11,0x7e}, {0x7f,0x49,0x49,0x49,0x36},
    {0x3e,0x41,0x41,0x41,0x22}, {0x7f,0x41,0x41,0x22,0x1c},
    {0x7f,0x49,0x49,0x49,0x41}, {0x7f,0x09,0x09,0x09,0x01},
    {0x3e,0x41,0x49,0x49,0x7a}, {0x7f,0x08,0x08,0x08,0x7f},
    {0x00,0x41,0x7f,0x41,0x00}, {0x20,0x40,0x41,0x3f,0x01},
    {0x7f,0x08,0x14,0x22,0x41}, {0x7f,0x40,0x40,0x40,0x40},
    {0x7f,0x02,0x0c,0x02,0x7f}, {0x7f,0x04,0x08,0x10,0x7f},
    {0x3e,0x41,0x41,0x41,0x3e}, {0x7f,0x09,0x09,0x09,0x06},
    {0x3e,0x41,0x51,0x21,0x5e}, {0x7f,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31}, {0x01,0x01,0x7f,0x01,0x01},
    {0x3f,0x40,0x40,0x40,0x3f}, {0x1f,0x20,0x40,0x20,0x1f},
    {0x3f,0x40,0x38,0x40,0x3f}, {0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07}, {0x61,0x51,0x49,0x45,0x43},
};

static const uint8_t digits[10][5] = {
    {0x3e,0x51,0x49,0x45,0x3e}, {0x00,0x42,0x7f,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4b,0x31},
    {0x18,0x14,0x12,0x7f,0x10}, {0x27,0x45,0x45,0x45,0x39},
    {0x3c,0x4a,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1e},
};

static void lcd_byte(uint8_t data)
{
    for (unsigned bit = 0; bit < 8; ++bit) {
        gpio_write(GPIOB, LCD_CLOCK, false);
        gpio_write(GPIOB, LCD_MOSI, (data & 0x80u) != 0);
        gpio_write(GPIOB, LCD_CLOCK, true);
        data <<= 1;
    }
    gpio_write(GPIOB, LCD_CLOCK, false);
}

static void lcd_command(uint8_t command)
{
    gpio_write(GPIOB, LCD_DATA, false);
    gpio_write(GPIOB, LCD_CS, false);
    lcd_byte(command);
    gpio_write(GPIOB, LCD_CS, true);
}

static void lcd_init(void)
{
    gpio_write(GPIOB, LCD_CS, true);
    for (unsigned pin = LCD_CS; pin <= LCD_MOSI; ++pin) {
        gpio_mode(GPIOB, pin, OUTPUT_2MHZ);
    }
    gpio_write(GPIOB, LCD_RESET, false);
    board_delay_us(100000);
    gpio_write(GPIOB, LCD_RESET, true);
    board_delay_us(20000);

    // Software reset followed by the LCD's staged analog power-up.
    const uint8_t power[] = { 0xe2, 0x2c, 0x2e, 0x2f };
    for (unsigned i = 0; i < sizeof power; ++i) {
        lcd_command(power[i]);
        board_delay_us(5000);
    }
    const uint8_t setup[] = { 0x23, 0x81, 0x28, 0xa2, 0xc8, 0xa0, 0x40, 0xaf };
    for (unsigned i = 0; i < sizeof setup; ++i) {
        lcd_command(setup[i]);
    }
}

static void lcd_line(unsigned row, const char *text)
{
    static const uint8_t space[5] = { 0 };
    lcd_command((uint8_t)(0xb0u | row));
    lcd_command(0x10);
    lcd_command(0x00);
    gpio_write(GPIOB, LCD_DATA, true);
    gpio_write(GPIOB, LCD_CS, false);
    unsigned columns = 0;
    for (; *text != '\0' && columns + 6 <= 128; ++text) {
        const uint8_t *glyph = space;
        if (*text >= 'A' && *text <= 'Z') {
            glyph = letters[*text - 'A'];
        } else if (*text >= '0' && *text <= '9') {
            glyph = digits[*text - '0'];
        }
        for (unsigned i = 0; i < 5; ++i) {
            lcd_byte(glyph[i]);
        }
        lcd_byte(0);
        columns += 6;
    }
    while (columns < 128) {
        lcd_byte(0);
        ++columns;
    }
    gpio_write(GPIOB, LCD_CS, true);
}

static void draw_page(void)
{
    if (bench_status.page == 0) {
        lcd_line(0, "AD9954");
        lcd_line(2, bench_status.pass ? "REGISTER PASS" : "REGISTER FAIL");
        lcd_line(4, "KEY1 NEXT PAGE");
    } else {
        lcd_line(0, "DC OUTPUT");
        lcd_line(2, bench_status.level ? "LEVEL B" : "LEVEL A");
        lcd_line(4, "KEY2 CHANGE LEVEL");
    }
}

static void check_dc(uint16_t expected, uint16_t received)
{
    bench_status.phase_expected = expected;
    bench_status.phase_received = received;
    uint32_t serial_config = bench_status.cfr2_sdo == DDS_CLOCK_CONFIG ? 0x240u : 0x40u;
    bench_status.live_cfr1 = dds_read_register(DDS_CFR1, 4);
    bench_status.live_cfr2 = dds_read_register(DDS_CFR2, 3);
    bench_status.live_ftw = dds_read_register(DDS_FTW0, 4);
    bench_status.pass = bench_status.live_cfr1 == serial_config &&
        bench_status.live_cfr2 == DDS_CLOCK_CONFIG &&
        bench_status.live_ftw == 0 && received == expected;
    if (!bench_status.pass) {
        ++bench_status.failures;
    }
    ++bench_status.checks;
}

static void set_dc(void)
{
    // Zero FTW holds the DAC at a fixed cosine value. The two phase
    // offsets bracket midscale without requesting either full-scale endpoint.
    uint16_t phase = bench_status.level ? 0x1200u : 0x0e00u;
    check_dc(phase, dds_set_dc_phase(phase));
}

int main(void)
{
    board_init();
    // The diagnostic area is NOLOAD so initialize its fields explicitly.
    bench_status.magic = 0;
    bench_status.cfr2_sdio = 0;
    bench_status.cfr2_sdo = 0;
    bench_status.phase_expected = 0;
    bench_status.phase_received = 0;
    bench_status.page = 0;
    bench_status.level = 0;
    bench_status.page_presses = 0;
    bench_status.level_presses = 0;
    bench_status.checks = 0;
    bench_status.pass = 0;
    bench_status.failures = 0;
    bench_status.magic = 0xad995402u;

    for (unsigned pin = KEY_PAGE; pin <= KEY_LEVEL; ++pin) {
        gpio_write(GPIOB, pin, true);
        gpio_mode(GPIOB, pin, INPUT_PULL);
    }
    lcd_init();
    for (unsigned row = 0; row < 8; ++row) {
        lcd_line(row, "");
    }

    dds_init_serial(true);
    bench_status.cfr2_sdio = dds_read_register(DDS_CFR2, 3);
    if (bench_status.cfr2_sdio != DDS_CLOCK_CONFIG) {
        dds_init_serial(false);
        bench_status.cfr2_sdo = dds_read_register(DDS_CFR2, 3);
        if (bench_status.cfr2_sdo != DDS_CLOCK_CONFIG) {
            dds_init_serial(true);
        }
    }
    set_dc();
    draw_page();

    unsigned tick = 0;
    uint8_t last = 0, stable = 0;
    for (;;) {
        board_delay_us(10000);
        uint8_t keys = (gpio_read(GPIOB, KEY_PAGE) ? 0u : 1u) |
                       (gpio_read(GPIOB, KEY_LEVEL) ? 0u : 2u);
        if (keys == last && keys != stable) {
            uint8_t newly_pressed = keys & (uint8_t)~stable;
            stable = keys;
            if (newly_pressed & 1u) {
                bench_status.page ^= 1u;
                ++bench_status.page_presses;
            }
            if (newly_pressed & 2u) {
                bench_status.level ^= 1u;
                ++bench_status.level_presses;
                set_dc();
            }
            if (newly_pressed != 0) {
                draw_page();
            }
        }
        last = keys;

        if (++tick == 100) {
            tick = 0;
            uint32_t last_pass = bench_status.pass;
            check_dc((uint16_t)bench_status.phase_expected,
                     (uint16_t)dds_read_register(DDS_POW0, 2));
            if (last_pass != bench_status.pass) {
                draw_page();
            }
        }
    }
}
