/* Bitfang 65 – Takt und Bus (PIO0 + Kern 1). Lizenz: MIT. */
#ifndef BF_BUS_H
#define BF_BUS_H
#include <stdint.h>
#include "regs.h"

extern bf_regs g_regs;

void bus_init(uint32_t cpu_hz);     /* PIO starten, Takt läuft danach */
void bus_start_core1(void);         /* Buskern auf Kern 1 */
void bus_set_clock(uint32_t cpu_hz);
uint32_t bus_get_clock(void);
void bus_halt(int on);              /* RDY: CPU anhalten (hält beim nächsten Lesezyklus) */

#endif
