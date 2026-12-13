/* Bitfang 65 – Pico-Grundfirmware (Etappe 4): eigener Modus.
 *   Kern 1: Bus (bus.c)
 *   Kern 0: Bild, USB-Tastatur, SD-Karte, Ton, Menü, Befehle der Pico-Schnittstelle
 * Lizenz: MIT. */
#include "audio.h"
#include "board.h"
#include "bus.h"
#include "files.h"
#include "keyboard.h"
#include "mcp.h"
#include "menu.h"
#include "bfpico.h"
#include "regs.h"
#include "video.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "hardware/structs/qmi.h"
#include "hardware/vreg.h"
#include "pico/rand.h"
#include "pico/stdlib.h"

#define SYS_KHZ 252000

static bf_pico pico;
static volatile int want_menu;
static int menu_active;
static menu_state ms;

/* ---------------------------------------------------------------- Rückrufe für bf_pico */
static void h_time(void *u, uint8_t o[6]) {
    (void)u;
    /* noch ohne Uhr (kommt mit dem ESP32-C3): Zeit seit dem Einschalten ab 1.1.2026 */
    uint32_t s = (uint32_t)(time_us_64() / 1000000u);
    uint32_t days = s / 86400;
    static const uint8_t mlen[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int y = 2026, m = 0;
    for (;;) {
        int yl = (y % 4 == 0) ? 366 : 365;
        if (days < (uint32_t)yl) break;
        days -= (uint32_t)yl; y++;
    }
    for (;;) {
        int ml = mlen[m] + (m == 1 && y % 4 == 0);
        if (days < (uint32_t)ml) break;
        days -= (uint32_t)ml; m++;
    }
    o[0] = (uint8_t)(s / 3600 % 24); o[1] = (uint8_t)(s / 60 % 60); o[2] = (uint8_t)(s % 60);
    o[3] = (uint8_t)(days + 1); o[4] = (uint8_t)(m + 1); o[5] = (uint8_t)(y - 2000);
}
static uint32_t h_random(void *u) { (void)u; return get_rand_32(); }
static void h_turbo(void *u, int on) { (void)u; ms.turbo = on != 0; bus_set_clock(on ? 2000000 : 1000000); }
static void h_menu(void *u) { (void)u; want_menu = 1; }
static void h_sound(void *u, int v, int hz, int d, int vol) { (void)u; audio_sound(v, hz, d, vol); }
static void h_play(void *u, const char *m) { (void)u; audio_play(m); }
static void h_quiet(void *u) { (void)u; audio_quiet(); }
static int h_open(void *u, int c, const char *n, int how) { mcp_led(1); int r = files_open(u, c, n, how); mcp_led(0); return r; }
static int h_read(void *u, int c, uint8_t *b, int n) { mcp_led(1); int r = files_read(u, c, b, n); mcp_led(0); return r; }
static int h_write(void *u, int c, const uint8_t *b, int n) { mcp_led(1); int r = files_write(u, c, b, n); mcp_led(0); return r; }

static const bf_host host = {
    h_open, files_close, h_read, h_write, files_dir, files_delete,
    h_time, h_random, h_turbo, h_menu, h_sound, h_play, h_quiet, NULL};

/* ---------------------------------------------------------------- Tastatur */
static void k_key(uint8_t c) {
    if (menu_active) {
        int r = menu_key(c, &ms);
        extern void menu_action(int r);
        menu_action(r);
    } else {
        bf_regs_key(&g_regs, &pico, c);
    }
}
static void k_stop(void) { if (!menu_active) bf_regs_stop(&g_regs); }
static void k_menu(void) { want_menu = 1; }
static void k_mods(uint8_t b) { g_regs.kmod = b; }

/* ---------------------------------------------------------------- Start und Reset */
static void cpu_reset(void) {
    mcp_reset(1);
    audio_quiet();
    bf_pico_init(&pico, &host);
    bf_regs_init(&g_regs, &pico);
    ms.turbo = 0;
    bus_set_clock(1000000);
    sleep_us(50);                         /* einige Takte mit /RESET low */
    mcp_reset(0);
}

static void menu_show(int on) {
    menu_active = on;
    bus_halt(on);
    if (on) {
        ms.card = files_card_ok();
        ms.keyboard = keyboard_connected();
        ms.mcp = mcp_present();
        uint8_t in = mcp_inputs();
        ms.sid1 = (in & MCP_IN_SID1) != 0;
        ms.sid2 = (in & MCP_IN_SID2) != 0;
        menu_open();
        menu_draw(&ms);
    }
}

void menu_action(int r) {
    switch (r) {
    case MENU_CLOSE: menu_show(0); break;
    case MENU_RESET: menu_show(0); cpu_reset(); break;
    case MENU_CHANGED:
        bus_set_clock(ms.turbo ? 2000000 : 1000000);
        keyboard_set_layout(ms.layout);
        menu_draw(&ms);
        break;
    default: menu_draw(&ms); break;
    }
}

/* Flash vor dem Hochtakten langsamer stellen: 252 MHz / 3 = 84 MHz (läuft aus dem RAM) */
static void __no_inline_not_in_flash_func(flash_slow)(void) {
    qmi_hw->m[0].timing = 1u << QMI_M0_TIMING_COOLDOWN_LSB | 2u << QMI_M0_TIMING_RXDELAY_LSB |
                          3u << QMI_M0_TIMING_CLKDIV_LSB;
    (void)qmi_hw->m[0].timing;
}

static void board_init(void) {
    /* 74HCT595 auf 0xFF: keine C64-Taste gedrückt (SN7407 sperrt) */
    const uint sr[] = {PIN_KB_SER, PIN_KB_SRCLK, PIN_KB_RCLK};
    for (int i = 0; i < 3; i++) { gpio_init(sr[i]); gpio_put(sr[i], 0); gpio_set_dir(sr[i], GPIO_OUT); }
    gpio_put(PIN_KB_SER, 1);
    for (int i = 0; i < 8; i++) { gpio_put(PIN_KB_SRCLK, 1); sleep_us(1); gpio_put(PIN_KB_SRCLK, 0); sleep_us(1); }
    gpio_put(PIN_KB_RCLK, 1); sleep_us(1); gpio_put(PIN_KB_RCLK, 0);

    /* TOD 50 Hz für die CIAs */
    gpio_set_function(PIN_TOD, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(PIN_TOD);
    pwm_config c = pwm_get_default_config();
    pwm_config_set_clkdiv(&c, 250.0f);                 /* 252 MHz / 250 = 1,008 MHz */
    pwm_config_set_wrap(&c, 20159);                    /* / 20160 = 50,0 Hz */
    pwm_init(slice, &c, false);
    pwm_set_gpio_level(PIN_TOD, 10080);
    pwm_set_enabled(slice, true);
}

int main(void) {
    flash_slow();
    vreg_set_voltage(VREG_VOLTAGE_1_20);
    sleep_ms(10);
    set_sys_clock_khz(SYS_KHZ, true);

    mcp_init();                           /* hält /RESET, Modus eigen */
    board_init();
    bf_pico_init(&pico, &host);
    bf_regs_init(&g_regs, &pico);
    video_init();
    bus_init(1000000);
    bus_start_core1();
    audio_init();
    kb_handler kh = {k_key, k_stop, k_menu, k_mods};
    keyboard_init(&kh);
    sleep_ms(1);
    mcp_reset(0);                         /* CPU läuft */

    uint32_t last_frame = 0;
    uint8_t last_in = 0;
    for (;;) {
        bf_regs_service(&g_regs, &pico);
        keyboard_task();
        audio_task();
        if (want_menu) { want_menu = 0; menu_show(!menu_active); }
        uint32_t f = video_frame();
        if (f != last_frame) {
            last_frame = f;
            if (!menu_active) video_render(&pico, (f / 20) & 1);
            if ((f & 3) == 0) {           /* Tasten am MCP23017 alle 4 Bilder */
                uint8_t in = mcp_inputs();
                if ((in & MCP_IN_MENU) && !(last_in & MCP_IN_MENU)) want_menu = 1;
                if ((in & MCP_IN_RESTORE) && !(last_in & MCP_IN_RESTORE)) k_stop();   /* eigener Modus: wie STOP */
                last_in = in;
            }
        }
    }
}
