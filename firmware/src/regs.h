/* Bitfang 65 – Register $C000–$C00F zwischen den beiden Kernen des RP2350.
 *
 * Kern 1 bedient den Bus und muss jeden Lesezugriff in etwa 40 Systemtakten beantworten.
 * Er hält deshalb alles, was die CPU sofort zurücklesen kann, selbst: Parameter, DATA-Puffer,
 * Tastaturpuffer und eine Schattenkopie des Cursors (rechnet CHROUT genauso wie pico.c).
 * Bildschirm, Befehle, Dateien und Ton laufen auf Kern 0 in bf_pico (emu/chipset/pico.c);
 * Kern 1 schickt ihm dazu Ereignisse in Schreibreihenfolge.
 *
 * Plattformneutral: Die Pico-Firmware und der Test auf dem PC (test/regs_test.c) benutzen
 * diese Datei unverändert. Lizenz: MIT. */
#ifndef BF_REGS_H
#define BF_REGS_H
#include <stdint.h>
#include "bfpico.h"

#define BF_EVQ 256           /* Ereignisse Kern 1 → Kern 0, Index läuft als uint8_t über */
#define BF_KRING 64

typedef struct {
    /* nur Kern 1 */
    uint8_t p[8], cmd;
    uint8_t din[256];
    uint16_t din_len;
    uint8_t data_fresh;
    uint8_t cx, cy, wrap;            /* Schattencursor */
    uint8_t cmd_pending;             /* Befehl abgeschickt, Ergebnis noch nicht übernommen */
    uint16_t dout_pos;

    /* Kern 0 → Kern 1 (gilt erst, wenn busy wieder 0 ist) */
    volatile uint8_t busy;
    volatile uint8_t err;
    volatile uint8_t new_data;
    volatile uint16_t dout_len;
    uint8_t dout[1024];
    uint8_t res_p[8];
    volatile uint8_t pub_cx, pub_cy, pub_wrap;
    volatile uint8_t kmod;           /* KSTAT Bit 0–5 */
    volatile uint8_t stop;           /* KSTAT Bit 6, Kern 1 löscht beim Lesen */

    /* Tastaturpuffer: Kern 0 schreibt, Kern 1 liest (beim Befehl INPUT auch Kern 0, mit Sperre) */
    uint8_t kring[BF_KRING];
    volatile uint8_t khead, ktail;

    /* Ereignisse: Kern 1 schreibt, Kern 0 liest */
    uint16_t evq[BF_EVQ];
    volatile uint8_t ehead, etail;

    /* nur Kern 0 */
    uint8_t input_active;
} bf_regs;

/* Sperre für den Tastaturpuffer; die Plattform setzt sie (Pico: Hardware-Spinlock) */
extern void bf_regs_lock(void);
extern void bf_regs_unlock(void);

void bf_regs_init(bf_regs *r, const bf_pico *s);

/* Kern 1: ein Buszugriff auf $C000–$C00F */
uint8_t bf_regs_read(bf_regs *r, uint8_t reg);
void bf_regs_write(bf_regs *r, uint8_t reg, uint8_t v);

/* Kern 0: Ereignisse abarbeiten; liefert die Anzahl */
int bf_regs_service(bf_regs *r, bf_pico *s);
/* Kern 0: Taste von der Tastatur (Editor oder Puffer) und STOP */
void bf_regs_key(bf_regs *r, bf_pico *s, uint8_t code);
void bf_regs_stop(bf_regs *r);

#endif
