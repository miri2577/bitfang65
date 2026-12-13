/* Bitfang 65 – Maschine im eigenen Modus: Speicherkarte wie im CPLD (docs/cpld.md),
 * RAM 512 KB, Flash SST39SF040 mit Befehlsfolgen, Pico-Register. */
#ifndef BF_MACHINE_H
#define BF_MACHINE_H
#include "cpu6502.h"
#include "../chipset/bfpico.h"

#define BF_RAM_SIZE (512 * 1024)
#define BF_FLASH_SIZE (512 * 1024)

typedef struct {
    cpu6502 cpu;
    bf_pico pico;
    uint8_t ram[BF_RAM_SIZE];
    uint8_t flash[BF_FLASH_SIZE];
    /* CPLD-Register (eigener Modus) */
    uint8_t fwin, fwe, obank, fpage;
    /* Flash-Befehlszustand */
    int fl_step, fl_cmd, fl_id;
    int flash_dirty;
    /* Takt */
    int turbo;
} bf_machine;

void bf_machine_init(bf_machine *m, const bf_host *host);
void bf_machine_reset(bf_machine *m);
uint8_t bf_machine_read(void *ctx, uint16_t a);
void bf_machine_write(void *ctx, uint16_t a, uint8_t v);
/* führt Befehle aus, bis mindestens `cycles` Takte vergangen sind */
void bf_machine_run(bf_machine *m, uint64_t cycles);

#endif
