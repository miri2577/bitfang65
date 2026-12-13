/* Bitfang 65 – USB-Tastatur (PIO-USB-Host) → Tastencodes der Pico-Schnittstelle. Lizenz: MIT. */
#ifndef BF_KEYBOARD_H
#define BF_KEYBOARD_H
#include <stdint.h>

enum { KB_LAYOUT_DE = 0, KB_LAYOUT_US = 1 };

/* Rückrufe an das Hauptprogramm */
typedef struct {
    void (*key)(uint8_t code);      /* Taste (ASCII bzw. Sondercode) */
    void (*stop)(void);             /* Strg+C oder Pause */
    void (*menu)(void);             /* F12 */
    void (*mods)(uint8_t bits);     /* KSTAT Bit 0–5 */
} kb_handler;

void keyboard_init(const kb_handler *h);
void keyboard_task(void);           /* oft aufrufen: USB und Tastenwiederholung */
void keyboard_set_layout(int layout);
int keyboard_get_layout(void);
int keyboard_connected(void);

/* reine Umsetzung (auch für Tests): HID-Code + Umschalttasten → Code, 0 = keiner */
uint8_t keyboard_translate(uint8_t usage, uint8_t mods, int layout);

#endif
