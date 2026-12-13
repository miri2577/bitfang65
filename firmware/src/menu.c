/* Bitfang 65 – Pico-Menü (F12, Taste MENÜ oder Befehl $41). Die CPU steht derweil (RDY).
 * Lizenz: MIT. */
#include "menu.h"
#include "board.h"
#include "video.h"
#include <stdio.h>

enum { IT_CONT, IT_RESET, IT_CLOCK, IT_LAYOUT, IT_MODE, IT_N };
static int sel;

static void line(int row, const char *t, int hi) {
    char buf[48];
    snprintf(buf, sizeof buf, "%-36s", t);
    video_text(2, row, buf, hi ? 6 : 1, hi ? 1 : 6);
}

void menu_draw(const menu_state *st) {
    video_fill(0, 0, 40, 25, 6);
    video_text(2, 1, "BITFANG 65 - MENUE", 7, 6);
    char t[48];
    for (int i = 0; i < IT_N; i++) {
        switch (i) {
        case IT_CONT: snprintf(t, sizeof t, " Weiter"); break;
        case IT_RESET: snprintf(t, sizeof t, " Neustart (Reset)"); break;
        case IT_CLOCK: snprintf(t, sizeof t, " Takt: %s", st->turbo ? "2 MHz (Turbo)" : "1 MHz"); break;
        case IT_LAYOUT: snprintf(t, sizeof t, " Tastatur: %s", st->layout ? "US" : "Deutsch"); break;
        case IT_MODE: snprintf(t, sizeof t, " Modus: eigen (Apple IIe, C64 folgen)"); break;
        }
        line(4 + i * 2, t, i == sel);
    }
    snprintf(t, sizeof t, "SD-Karte:  %s", st->card ? "bereit" : "keine");
    video_text(2, 16, t, 15, 6);
    snprintf(t, sizeof t, "Tastatur:  %s", st->keyboard ? "verbunden" : "keine");
    video_text(2, 17, t, 15, 6);
    snprintf(t, sizeof t, "MCP23017:  %s", st->mcp ? "ok" : "antwortet nicht");
    video_text(2, 18, t, 15, 6);
    snprintf(t, sizeof t, "SID 1/2:   %s / %s", st->sid1 ? "ja" : "nein", st->sid2 ? "ja" : "nein");
    video_text(2, 19, t, 15, 6);
    snprintf(t, sizeof t, "Firmware %d", FW_VERSION);
    video_text(2, 21, t, 15, 6);
    video_text(2, 23, "Cursor, RETURN; ESC/F12 zurueck", 15, 6);
}

void menu_open(void) { sel = 0; }

int menu_key(uint8_t k, menu_state *st) {
    switch (k) {
    case 145: sel = (sel + IT_N - 1) % IT_N; break;
    case 17: sel = (sel + 1) % IT_N; break;
    case 27: return MENU_CLOSE;
    case 13: case ' ': case 29: case 157:
        switch (sel) {
        case IT_CONT: return MENU_CLOSE;
        case IT_RESET: return MENU_RESET;
        case IT_CLOCK: st->turbo = !st->turbo; return MENU_CHANGED;
        case IT_LAYOUT: st->layout = !st->layout; return MENU_CHANGED;
        default: break;
        }
        break;
    default: break;
    }
    return MENU_NONE;
}
