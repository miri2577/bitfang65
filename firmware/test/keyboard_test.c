/* Bitfang 65 – Test der Tastenumsetzung (keyboard.c) auf dem PC. */
#include <stdio.h>
#include "keyboard.h"
#define SH 0x02
#define AG 0x40
#define CT 0x01
static int fails;
static void t(const char *what, uint8_t u, uint8_t m, int lay, uint8_t want) {
    uint8_t got = keyboard_translate(u, m, lay);
    if (got != want) { printf("FEHLER %-22s %d statt %d\n", what, got, want); fails++; }
}
int main(void) {
    t("DE z (Taste Y)", 0x1C, 0, KB_LAYOUT_DE, 'z');
    t("DE y (Taste Z)", 0x1D, 0, KB_LAYOUT_DE, 'y');
    t("DE Umschalt+7 = /", 0x24, SH, KB_LAYOUT_DE, '/');
    t("DE Umschalt+2 = \"", 0x1F, SH, KB_LAYOUT_DE, '"');
    t("DE Umschalt+0 = =", 0x27, SH, KB_LAYOUT_DE, '=');
    t("DE AltGr+Q = @", 0x14, AG, KB_LAYOUT_DE, '@');
    t("DE AltGr+8 = [", 0x25, AG, KB_LAYOUT_DE, '[');
    t("DE AltGr+ss = \\", 0x2D, AG, KB_LAYOUT_DE, '\\');
    t("DE Umschalt+ss = ?", 0x2D, SH, KB_LAYOUT_DE, '?');
    t("DE - (rechts)", 0x38, 0, KB_LAYOUT_DE, '-');
    t("DE Umschalt+. = :", 0x37, SH, KB_LAYOUT_DE, ':');
    t("DE Umschalt+, = ;", 0x36, SH, KB_LAYOUT_DE, ';');
    t("DE + ", 0x30, 0, KB_LAYOUT_DE, '+');
    t("DE Umschalt++ = *", 0x30, SH, KB_LAYOUT_DE, '*');
    t("DE <", 0x64, 0, KB_LAYOUT_DE, '<');
    t("DE AltGr+< = |", 0x64, AG, KB_LAYOUT_DE, '|');
    t("DE ae = nichts", 0x34, 0, KB_LAYOUT_DE, 0);
    t("US Umschalt+2 = @", 0x1F, SH, KB_LAYOUT_US, '@');
    t("US ;", 0x33, 0, KB_LAYOUT_US, ';');
    t("US Umschalt+' = \"", 0x34, SH, KB_LAYOUT_US, '"');
    t("RETURN", 0x28, 0, KB_LAYOUT_DE, 13);
    t("Rueckschritt", 0x2A, 0, KB_LAYOUT_DE, 8);
    t("ESC", 0x29, 0, KB_LAYOUT_DE, 27);
    t("Leertaste", 0x2C, 0, KB_LAYOUT_DE, ' ');
    t("Cursor hoch", 0x52, 0, KB_LAYOUT_DE, 145);
    t("Cursor links", 0x50, 0, KB_LAYOUT_DE, 157);
    t("F1", 0x3A, 0, KB_LAYOUT_DE, 133);
    t("F8", 0x41, 0, KB_LAYOUT_DE, 140);
    t("Einfg", 0x49, 0, KB_LAYOUT_DE, 148);
    t("Umschalt+Pos1", 0x4A, SH, KB_LAYOUT_DE, 147);
    t("Strg+A", 0x04, CT, KB_LAYOUT_DE, 1);
    t("Ziffernblock 5", 0x5D, 0, KB_LAYOUT_DE, '5');
    printf(fails ? "%d FEHLER\n" : "alle Tasten richtig\n", fails);
    return fails;
}
