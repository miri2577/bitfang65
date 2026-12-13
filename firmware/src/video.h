/* Bitfang 65 – Bild über HDMI (DVI-Signale aus HSTX), 640 × 480 bei 60 Hz.
 * Bildfläche 320 × 200, doppelt breit und hoch, Rahmen oben und unten. Lizenz: MIT. */
#ifndef BF_VIDEO_H
#define BF_VIDEO_H
#include <stdint.h>
#include "bfpico.h"

#define VID_W 320
#define VID_H 200

void video_init(void);                       /* clk_sys muss 252 MHz sein */
void video_render(const bf_pico *s, int blink);
/* Zeichen direkt ins Bild (Menü über dem Bild) */
void video_text(int col, int row, const char *t, uint8_t fg, uint8_t bg);
void video_fill(int col, int row, int w, int h, uint8_t c);
uint32_t video_frame(void);                  /* Bildzähler, steigt mit 60 Hz */

#endif
