/* Bitfang 65 – HDMI über HSTX. Grundgerüst nach pico-examples/hstx/dvi_out_hstx_encoder
 * (Copyright (c) 2024 Raspberry Pi (Trading) Ltd., BSD-3-Clause), angepasst: RGB565,
 * jedes Pixel doppelt breit (zwei Ausgaben je FIFO-Wort) und doppelt hoch.
 * Lizenz der Änderungen: MIT. */
#include "video.h"
#include "board.h"
#include "font.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/structs/bus_ctrl.h"
#include "hardware/structs/hstx_ctrl.h"
#include "hardware/structs/hstx_fifo.h"
#include <string.h>

#define TMDS_CTRL_00 0x354u
#define TMDS_CTRL_01 0x0abu
#define TMDS_CTRL_10 0x154u
#define TMDS_CTRL_11 0x2abu
#define SYNC_V0_H0 (TMDS_CTRL_00 | (TMDS_CTRL_00 << 10) | (TMDS_CTRL_00 << 20))
#define SYNC_V0_H1 (TMDS_CTRL_01 | (TMDS_CTRL_00 << 10) | (TMDS_CTRL_00 << 20))
#define SYNC_V1_H0 (TMDS_CTRL_10 | (TMDS_CTRL_00 << 10) | (TMDS_CTRL_00 << 20))
#define SYNC_V1_H1 (TMDS_CTRL_11 | (TMDS_CTRL_00 << 10) | (TMDS_CTRL_00 << 20))

#define H_FRONT 16
#define H_SYNC  96
#define H_BACK  48
#define H_ACTIVE 640
#define V_FRONT 10
#define V_SYNC  2
#define V_BACK  33
#define V_ACTIVE 480
#define V_TOTAL (V_FRONT + V_SYNC + V_BACK + V_ACTIVE)
#define V_BLANK (V_FRONT + V_SYNC + V_BACK)
#define BORDER_LINES ((V_ACTIVE - 2 * VID_H) / 2)   /* 40 Zeilen oben und unten */

#define CMD_RAW         (0x0u << 12)
#define CMD_RAW_REPEAT  (0x1u << 12)
#define CMD_TMDS        (0x2u << 12)
#define CMD_NOP         (0xfu << 12)

static uint32_t vblank_vsync_off[] = {
    CMD_RAW_REPEAT | H_FRONT, SYNC_V1_H1, CMD_RAW_REPEAT | H_SYNC, SYNC_V1_H0,
    CMD_RAW_REPEAT | (H_BACK + H_ACTIVE), SYNC_V1_H1, CMD_NOP};
static uint32_t vblank_vsync_on[] = {
    CMD_RAW_REPEAT | H_FRONT, SYNC_V0_H1, CMD_RAW_REPEAT | H_SYNC, SYNC_V0_H0,
    CMD_RAW_REPEAT | (H_BACK + H_ACTIVE), SYNC_V0_H1, CMD_NOP};
static uint32_t vactive_line[] = {
    CMD_RAW_REPEAT | H_FRONT, SYNC_V1_H1, CMD_NOP, CMD_RAW_REPEAT | H_SYNC, SYNC_V1_H0, CMD_NOP,
    CMD_RAW_REPEAT | H_BACK, SYNC_V1_H1, CMD_TMDS | H_ACTIVE};

/* je Bildpunkt ein Wort: RGB565 in beiden Hälften, HSTX gibt es zweimal aus */
static uint32_t fb[VID_H][VID_W];
static uint32_t border_line[VID_W];
static uint32_t pal[16];

static int ch_ping, ch_pong;
static bool dma_pong;
static uint v_scanline = 2;
static bool cmdlist_posted;
static volatile uint32_t frames;

static void __not_in_flash_func(dma_irq)(void) {
    uint ch_num = dma_pong ? ch_pong : ch_ping;
    dma_channel_hw_t *ch = &dma_hw->ch[ch_num];
    dma_hw->intr = 1u << ch_num;
    dma_pong = !dma_pong;
    if (v_scanline >= V_FRONT && v_scanline < V_FRONT + V_SYNC) {
        ch->read_addr = (uintptr_t)vblank_vsync_on;
        ch->transfer_count = count_of(vblank_vsync_on);
    } else if (v_scanline < V_BLANK) {
        ch->read_addr = (uintptr_t)vblank_vsync_off;
        ch->transfer_count = count_of(vblank_vsync_off);
    } else if (!cmdlist_posted) {
        ch->read_addr = (uintptr_t)vactive_line;
        ch->transfer_count = count_of(vactive_line);
        cmdlist_posted = true;
    } else {
        int a = (int)v_scanline - V_BLANK - BORDER_LINES;
        const uint32_t *src = (a < 0 || a >= 2 * VID_H) ? border_line : fb[a >> 1];
        ch->read_addr = (uintptr_t)src;
        ch->transfer_count = VID_W;
        cmdlist_posted = false;
    }
    if (!cmdlist_posted) {
        if (++v_scanline == V_TOTAL) { v_scanline = 0; frames++; }
    }
}

static uint32_t rgb565w(uint32_t rgb) {
    uint32_t r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
    uint32_t c = (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3;
    return c << 16 | c;
}

void video_init(void) {
    for (int i = 0; i < 16; i++) pal[i] = rgb565w(bf_palette[i]);
    for (int i = 0; i < VID_W; i++) border_line[i] = pal[14];

    /* 252 MHz / 2 = 126 MHz HSTX, zwei Bit je Takt → 252 Mbit/s = 25,2 MHz Pixeltakt */
    clock_configure(clk_hstx, 0, CLOCKS_CLK_HSTX_CTRL_AUXSRC_VALUE_CLK_SYS,
                    clock_get_hz(clk_sys), clock_get_hz(clk_sys) / 2);

    /* RGB565: Rot Bit 15–11, Grün 10–5, Blau 4–0 an die Spitze (Bit 7) der Kanäle drehen */
    hstx_ctrl_hw->expand_tmds =
        4  << HSTX_CTRL_EXPAND_TMDS_L2_NBITS_LSB | 8  << HSTX_CTRL_EXPAND_TMDS_L2_ROT_LSB |
        5  << HSTX_CTRL_EXPAND_TMDS_L1_NBITS_LSB | 3  << HSTX_CTRL_EXPAND_TMDS_L1_ROT_LSB |
        4  << HSTX_CTRL_EXPAND_TMDS_L0_NBITS_LSB | 29 << HSTX_CTRL_EXPAND_TMDS_L0_ROT_LSB;
    /* zwei Pixel je Wort, beide aus derselben Hälfte (16er-Schritt, beide Hälften gleich) */
    hstx_ctrl_hw->expand_shift =
        2  << HSTX_CTRL_EXPAND_SHIFT_ENC_N_SHIFTS_LSB | 16 << HSTX_CTRL_EXPAND_SHIFT_ENC_SHIFT_LSB |
        1  << HSTX_CTRL_EXPAND_SHIFT_RAW_N_SHIFTS_LSB | 0  << HSTX_CTRL_EXPAND_SHIFT_RAW_SHIFT_LSB;
    hstx_ctrl_hw->csr = 0;
    hstx_ctrl_hw->csr = HSTX_CTRL_CSR_EXPAND_EN_BITS | 5u << HSTX_CTRL_CSR_CLKDIV_LSB |
                        5u << HSTX_CTRL_CSR_N_SHIFTS_LSB | 2u << HSTX_CTRL_CSR_SHIFT_LSB | HSTX_CTRL_CSR_EN_BITS;

    /* GP12/13 D0, GP14/15 Takt, GP16/17 D2, GP18/19 D1 (wie Adafruit und pico-examples) */
    hstx_ctrl_hw->bit[2] = HSTX_CTRL_BIT0_CLK_BITS;
    hstx_ctrl_hw->bit[3] = HSTX_CTRL_BIT0_CLK_BITS | HSTX_CTRL_BIT0_INV_BITS;
    static const int lane_to_bit[3] = {0, 6, 4};
    for (uint lane = 0; lane < 3; ++lane) {
        int bit = lane_to_bit[lane];
        uint32_t sel = (lane * 10) << HSTX_CTRL_BIT0_SEL_P_LSB | (lane * 10 + 1) << HSTX_CTRL_BIT0_SEL_N_LSB;
        hstx_ctrl_hw->bit[bit] = sel;
        hstx_ctrl_hw->bit[bit + 1] = sel | HSTX_CTRL_BIT0_INV_BITS;
    }
    for (int i = PIN_HSTX0; i <= PIN_HSTX0 + 7; ++i) gpio_set_function(i, GPIO_FUNC_HSTX);

    ch_ping = dma_claim_unused_channel(true);
    ch_pong = dma_claim_unused_channel(true);
    dma_channel_config c = dma_channel_get_default_config(ch_ping);
    channel_config_set_chain_to(&c, ch_pong);
    channel_config_set_dreq(&c, DREQ_HSTX);
    dma_channel_configure(ch_ping, &c, &hstx_fifo_hw->fifo, vblank_vsync_off, count_of(vblank_vsync_off), false);
    c = dma_channel_get_default_config(ch_pong);
    channel_config_set_chain_to(&c, ch_ping);
    channel_config_set_dreq(&c, DREQ_HSTX);
    dma_channel_configure(ch_pong, &c, &hstx_fifo_hw->fifo, vblank_vsync_off, count_of(vblank_vsync_off), false);

    dma_hw->ints0 = (1u << ch_ping) | (1u << ch_pong);
    dma_hw->inte0 = (1u << ch_ping) | (1u << ch_pong);
    irq_set_exclusive_handler(DMA_IRQ_0, dma_irq);
    irq_set_priority(DMA_IRQ_0, 0);              /* vor dem USB-Zeitgeber */
    irq_set_enabled(DMA_IRQ_0, true);
    bus_ctrl_hw->priority = BUSCTRL_BUS_PRIORITY_DMA_W_BITS | BUSCTRL_BUS_PRIORITY_DMA_R_BITS;
    dma_channel_start(ch_ping);
}

uint32_t video_frame(void) { return frames; }

void video_render(const bf_pico *s, int blink) {
    uint32_t bc = pal[s->border & 15];
    if (border_line[0] != bc) for (int i = 0; i < VID_W; i++) border_line[i] = bc;
    uint32_t bg = pal[s->bg & 15];
    if (s->mode == 1) {
        for (int y = 0; y < VID_H; y++) {
            const uint8_t *src = s->gfx[y];
            uint32_t *dst = fb[y];
            for (int x = 0; x < VID_W; x++) dst[x] = pal[src[x] & 15];
        }
        if (blink && s->cy < BF_ROWS) {
            uint32_t *row = fb[s->cy * 8 + 7] + s->cx * 8;
            for (int x = 0; x < 8; x++) row[x] = pal[s->fg & 15];
        }
        return;
    }
    for (int cy = 0; cy < BF_ROWS; cy++) {
        for (int cx = 0; cx < BF_COLS; cx++) {
            uint8_t c = s->col[cy][cx];
            const uint8_t *glyph = bf_font[s->chr[cy][cx]];
            int inv = (c & 0x80) != 0;
            if (blink && cx == s->cx && cy == s->cy) inv = !inv;
            uint32_t f = pal[c & 15], b = bg;
            if (inv) { uint32_t t = f; f = b; b = t; }
            for (int fy = 0; fy < 8; fy++) {
                uint8_t bits = glyph[fy];
                uint32_t *dst = fb[cy * 8 + fy] + cx * 8;
                for (int x = 0; x < 8; x++) dst[x] = ((bits >> x) & 1) ? f : b;
            }
        }
    }
}

void video_fill(int col, int row, int w, int h, uint8_t c) {
    for (int y = row * 8; y < (row + h) * 8 && y < VID_H; y++)
        for (int x = col * 8; x < (col + w) * 8 && x < VID_W; x++) fb[y][x] = pal[c & 15];
}

void video_text(int col, int row, const char *t, uint8_t fg, uint8_t bg) {
    for (; *t && col < BF_COLS; t++, col++) {
        const uint8_t *glyph = bf_font[(uint8_t)*t];
        for (int fy = 0; fy < 8; fy++) {
            uint32_t *dst = fb[row * 8 + fy] + col * 8;
            for (int x = 0; x < 8; x++) dst[x] = ((glyph[fy] >> x) & 1) ? pal[fg & 15] : pal[bg & 15];
        }
    }
}
