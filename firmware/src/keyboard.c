/* Bitfang 65 – USB-Tastatur über PIO-USB und TinyUSB-Host. Lizenz: MIT.
 * Codes nach docs/pico-schnittstelle.md: ASCII, Cursor 17/145/29/157, F1–F8 133–140,
 * Einfg 148, Pos1 19, Umschalt+Pos1 147, RETURN 13, Rückschritt 8, ESC 27. */
#include "keyboard.h"
#include "board.h"

#ifndef KB_TRANSLATE_ONLY
#include <stdbool.h>
#include "tusb.h"
#include "pio_usb.h"
#include "hardware/dma.h"
#include "pico/time.h"
#endif

/* HID-Umschaltbits */
#define M_LCTRL 0x01
#define M_LSHIFT 0x02
#define M_LALT 0x04
#define M_LGUI 0x08
#define M_RCTRL 0x10
#define M_RSHIFT 0x20
#define M_RALT 0x40   /* AltGr */
#define M_RGUI 0x80

/* 0x04–0x38: ohne / mit Umschalt; 0 = kein ASCII-Zeichen */
static const char us_lo[] = "abcdefghijklmnopqrstuvwxyz1234567890\r\x1b\b\t -=[]\\#;'`,./";
static const char us_hi[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\r\x1b\b\t _+{}|~:\"~<>?";
static const char de_lo[] = "abcdefghijklmnopqrstuvwxzy1234567890\r\x1b\b\t \0\0\0+##\0\0^,.-";
static const char de_hi[] = "ABCDEFGHIJKLMNOPQRSTUVWXZY!\"\0$%&/()=\r\x1b\b\t ?`\0*''\0\0\0;:_";

static uint8_t altgr_de(uint8_t u) {
    switch (u) {
    case 0x14: return '@';   /* Q */
    case 0x24: return '{';   /* 7 */
    case 0x25: return '[';   /* 8 */
    case 0x26: return ']';   /* 9 */
    case 0x27: return '}';   /* 0 */
    case 0x2D: return '\\';  /* ß */
    case 0x30: return '~';   /* + */
    case 0x64: return '|';   /* < */
    default: return 0;
    }
}

uint8_t keyboard_translate(uint8_t u, uint8_t mods, int layout) {
    int shift = (mods & (M_LSHIFT | M_RSHIFT)) != 0;
    int ctrl = (mods & (M_LCTRL | M_RCTRL)) != 0;
    int altgr = (mods & M_RALT) != 0 || (layout == KB_LAYOUT_DE && ctrl && (mods & M_LALT));
    switch (u) {
    case 0x4F: return 29;            /* rechts */
    case 0x50: return 157;           /* links */
    case 0x51: return 17;            /* runter */
    case 0x52: return 145;           /* hoch */
    case 0x49: return 148;           /* Einfg */
    case 0x4A: return shift ? 147 : 19;  /* Pos1 */
    case 0x4C: return 8;             /* Entf wie Rückschritt (C64: INST/DEL) */
    case 0x58: return 13;            /* Ziffernblock Enter */
    case 0x54: return '/';
    case 0x55: return '*';
    case 0x56: return '-';
    case 0x57: return '+';
    case 0x62: return '0';
    case 0x63: return layout == KB_LAYOUT_DE ? ',' : '.';
    default: break;
    }
    if (u >= 0x3A && u <= 0x41) return (uint8_t)(133 + u - 0x3A);  /* F1–F8 */
    if (u >= 0x59 && u <= 0x61) return (uint8_t)('1' + u - 0x59);  /* Ziffernblock 1–9 */
    if (layout == KB_LAYOUT_DE && altgr) return altgr_de(u);
    if (u == 0x64) return layout == KB_LAYOUT_DE ? (shift ? '>' : '<') : (shift ? '|' : '\\');
    if (u < 0x04 || u > 0x38) return 0;
    const char *t = layout == KB_LAYOUT_DE ? (shift ? de_hi : de_lo) : (shift ? us_hi : us_lo);
    uint8_t c = (uint8_t)t[u - 0x04];
    if (ctrl && !altgr && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) return (uint8_t)((c & 0x1F));
    return c;
}

#ifndef KB_TRANSLATE_ONLY
static kb_handler H;
static int layout = KB_LAYOUT_DE;
static uint8_t prev[6];
static uint8_t cur_mods;
static uint8_t rep_usage;
static absolute_time_t rep_next;
static int kbd_count;

void keyboard_set_layout(int l) { layout = l; }
int keyboard_get_layout(void) { return layout; }
int keyboard_connected(void) { return kbd_count > 0; }

static void press(uint8_t u) {
    int ctrl = (cur_mods & (M_LCTRL | M_RCTRL)) != 0;
    if (u == 0x48 || (ctrl && u == 0x06)) { if (H.stop) H.stop(); return; }   /* Pause, Strg+C */
    if (u == 0x45) { if (H.menu) H.menu(); return; }                           /* F12 */
    uint8_t c = keyboard_translate(u, cur_mods, layout);
    if (c && H.key) H.key(c);
}

static void report(const hid_keyboard_report_t *r) {
    if (r->modifier != cur_mods) {
        cur_mods = r->modifier;
        uint8_t b = 0;
        if (cur_mods & (M_LSHIFT | M_RSHIFT)) b |= 1;
        if (cur_mods & (M_LCTRL | M_RCTRL)) b |= 2;
        if (cur_mods & M_LALT) b |= 4;
        if (cur_mods & M_RALT) b |= 8;
        if (cur_mods & (M_LGUI | M_RGUI)) b |= 16;
        if (H.mods) H.mods(b);
    }
    for (int i = 0; i < 6; i++) {
        uint8_t u = r->keycode[i];
        if (u < 4) continue;                       /* 1 = Rollover-Fehler */
        int was = 0;
        for (int j = 0; j < 6; j++) if (prev[j] == u) was = 1;
        if (!was) {
            press(u);
            rep_usage = u;
            rep_next = make_timeout_time_ms(500);
        }
    }
    int still = 0;
    for (int i = 0; i < 6; i++) if (r->keycode[i] == rep_usage) still = 1;
    if (!still) rep_usage = 0;
    for (int i = 0; i < 6; i++) prev[i] = r->keycode[i];
}

void tuh_hid_mount_cb(uint8_t dev, uint8_t idx, uint8_t const *desc, uint16_t len) {
    (void)desc; (void)len;
    if (tuh_hid_interface_protocol(dev, idx) == HID_ITF_PROTOCOL_KEYBOARD) {
        kbd_count++;
        tuh_hid_set_protocol(dev, idx, HID_PROTOCOL_BOOT);
    }
    tuh_hid_receive_report(dev, idx);
}

void tuh_hid_umount_cb(uint8_t dev, uint8_t idx) {
    if (tuh_hid_interface_protocol(dev, idx) == HID_ITF_PROTOCOL_KEYBOARD && kbd_count > 0) kbd_count--;
}

void tuh_hid_report_received_cb(uint8_t dev, uint8_t idx, uint8_t const *rep, uint16_t len) {
    if (tuh_hid_interface_protocol(dev, idx) == HID_ITF_PROTOCOL_KEYBOARD && len >= sizeof(hid_keyboard_report_t))
        report((const hid_keyboard_report_t *)rep);
    tuh_hid_receive_report(dev, idx);
}

void keyboard_init(const kb_handler *h) {
    H = *h;
    pio_usb_configuration_t cfg = PIO_USB_DEFAULT_CONFIG;
    cfg.pin_dp = PIN_USB_DP;
    cfg.pio_tx_num = 1;              /* PIO0 gehört dem Bus; PIO1 mit Pinfenster 16–47 */
    cfg.pio_rx_num = 1;
    cfg.tx_ch = dma_claim_unused_channel(true);
    dma_channel_unclaim(cfg.tx_ch);  /* PIO-USB beansprucht ihn selbst */
    tuh_configure(BOARD_TUH_RHPORT, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &cfg);
    tuh_init(BOARD_TUH_RHPORT);
}

void keyboard_task(void) {
    tuh_task();
    if (rep_usage && absolute_time_diff_us(rep_next, get_absolute_time()) >= 0) {
        press(rep_usage);
        rep_next = make_timeout_time_ms(33);
    }
}
#endif
