/* Bitfang 65 – Pico-Menü. Lizenz: MIT. */
#ifndef BF_MENU_H
#define BF_MENU_H
#include <stdint.h>

typedef struct { int turbo, layout, card, keyboard, mcp, sid1, sid2; } menu_state;
enum { MENU_NONE, MENU_CLOSE, MENU_RESET, MENU_CHANGED };

void menu_open(void);
void menu_draw(const menu_state *st);
int menu_key(uint8_t code, menu_state *st);

#endif
