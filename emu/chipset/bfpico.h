/* Bitfang 65 – „Chipsatz“ des eigenen Modus: Register $C000–$C00F, Text- und Grafikbild,
 * Tastaturpuffer, Befehle. Plattformunabhängig: Emulator (SDL) und Pico-Firmware benutzen
 * diesen Code; Dateien, Uhr, Ton und Takt liefern Rückruffunktionen der Plattform.
 * Beschreibung der Schnittstelle: docs/pico-schnittstelle.md */
#ifndef BF_PICO_H
#define BF_PICO_H
#include <stdint.h>

#define BF_COLS 40
#define BF_ROWS 25
#define BF_GFX_W 320
#define BF_GFX_H 200
#define BF_BORDER 32
#define BF_FB_W (BF_GFX_W + 2 * BF_BORDER)
#define BF_FB_H (BF_GFX_H + 2 * BF_BORDER)

typedef struct {
    /* Dateien (Kanal 0–3); Rückgabe Fehlercode nach docs/pico-schnittstelle.md */
    int (*open)(void *u, int ch, const char *name, int how);
    void (*close)(void *u, int ch);
    int (*read)(void *u, int ch, uint8_t *buf, int n);          /* liefert Anzahl, 0 = Ende */
    int (*write)(void *u, int ch, const uint8_t *buf, int n);   /* Fehlercode */
    int (*dir)(void *u, const char *pattern, char *out, int max); /* Text, Zeilen mit \r */
    int (*del)(void *u, const char *name);
    void (*time)(void *u, uint8_t out[6]);
    uint32_t (*random)(void *u);
    void (*turbo)(void *u, int on);
    void (*menu)(void *u);
    void (*sound)(void *u, int voice, int freq, int dur60, int vol);
    void (*play)(void *u, const char *mml);
    void (*quiet)(void *u);
    void *user;
} bf_host;

typedef struct {
    /* Bild */
    uint8_t chr[BF_ROWS][BF_COLS];
    uint8_t col[BF_ROWS][BF_COLS];   /* Bit 0–3 Farbe, Bit 7 invers */
    uint8_t gfx[BF_GFX_H][BF_GFX_W]; /* Grafikmodus: Farbindex je Pixel */
    uint8_t mode;                    /* 0 Text, 1 Grafik */
    uint8_t fg, bg, border, inverse;
    uint8_t cx, cy;
    uint8_t wrap;                    /* letzte Spalte beschrieben, Umbruch erst beim nächsten Zeichen */
    uint8_t link[BF_ROWS];           /* 1 = Zeile setzt die vorige logische Zeile fort */
    /* Bildschirmeditor (Befehl INPUT) */
    uint8_t editing, ed_row, ed_col;
    /* Tastatur */
    uint8_t kbuf[64];
    uint8_t khead, ktail;
    uint8_t kstat;                   /* Bit 6 STOP, Bit 0–5 Umschalttasten */
    /* Befehle */
    uint8_t p[8];
    uint8_t cmd, status;
    uint8_t din[256];  int din_len;              /* von der CPU geschrieben */
    uint8_t dout[1024]; int dout_len, dout_pos;  /* für die CPU zum Lesen */
    int data_fresh;                              /* nächstes DATA-Schreiben beginnt neuen Puffer */
    bf_host host;
} bf_pico;

void bf_pico_init(bf_pico *s, const bf_host *host);
uint8_t bf_pico_read(bf_pico *s, uint8_t reg);
void bf_pico_write(bf_pico *s, uint8_t reg, uint8_t v);
void bf_pico_key(bf_pico *s, uint8_t code);   /* Taste in den Puffer */
void bf_pico_stop(bf_pico *s);                /* STOP-Taste */
void bf_pico_putc(bf_pico *s, uint8_t ch);    /* wie CHROUT */
/* Bild in ein 32-Bit-RGB-Feld (BF_FB_W x BF_FB_H) zeichnen; blink = Cursor sichtbar */
void bf_pico_render(const bf_pico *s, uint32_t *fb, int blink);

extern const uint32_t bf_palette[16];

#endif
