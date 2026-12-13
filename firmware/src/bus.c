/* Bitfang 65 – Takt und Bus: PIO0 erzeugt /PHI0_OUT und liest den Bus, Kern 1 beantwortet
 * $C000–$C00F. Kern 1 läuft ohne Interrupts und nur aus dem SRAM. Lizenz: MIT. */
#include "bus.h"
#include "board.h"
#include "bus.pio.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "pico/multicore.h"

#define BUS_PIO pio0
#define BUS_SM  0

bf_regs g_regs;
static uint32_t cur_hz;
static spin_lock_t *klock;
static uint32_t klock_irq;

/* Sperre für den Tastaturpuffer. Kern 0 sperrt dabei seine Interrupts, damit Kern 1 nie
 * länger als ein paar Takte warten muss. */
void __not_in_flash_func(bf_regs_lock)(void) {
    if (get_core_num() == 0) klock_irq = spin_lock_blocking(klock);
    else spin_lock_unsafe_blocking(klock);
}
void __not_in_flash_func(bf_regs_unlock)(void) {
    if (get_core_num() == 0) spin_unlock(klock, klock_irq);
    else spin_unlock_unsafe(klock);
}

void bus_set_clock(uint32_t hz) {
    cur_hz = hz;
    float div = (float)clock_get_hz(clk_sys) / (64.0f * (float)hz);
    pio_sm_set_clkdiv(BUS_PIO, BUS_SM, div);
}

uint32_t bus_get_clock(void) { return cur_hz; }

void bus_halt(int on) { gpio_put(PIN_RDY, on ? 0 : 1); }

void bus_init(uint32_t hz) {
    klock = spin_lock_init(spin_lock_claim_unused(true));

    /* Steuerleitungen, die der PIO nicht bedient */
    const uint out_hi[] = {PIN_INH, PIN_RDY, PIN_IRQ, PIN_NMI};
    for (unsigned i = 0; i < count_of(out_hi); i++) {
        gpio_init(out_hi[i]);
        gpio_put(out_hi[i], 1);
        gpio_set_dir(out_hi[i], GPIO_OUT);
    }

    PIO pio = BUS_PIO;
    uint off = pio_add_program(pio, &bus6502_program);
    pio_sm_config c = bus6502_program_get_default_config(off);
    sm_config_set_in_pins(&c, PIN_PD0);
    sm_config_set_out_pins(&c, PIN_PD0, 8);
    sm_config_set_set_pins(&c, PIN_OE_D, 2);
    sm_config_set_sideset_pins(&c, PIN_PHI0N);
    sm_config_set_jmp_pin(&c, PIN_RW);
    sm_config_set_in_shift(&c, true, false, 32);
    sm_config_set_out_shift(&c, true, false, 32);

    for (uint p = PIN_PD0; p <= PIN_RW; p++) {
        pio_gpio_init(pio, p);
        gpio_set_pulls(p, false, false);
    }
    const uint outs[] = {PIN_PHI0N, PIN_OE_AL, PIN_OE_AH, PIN_OE_D, PIN_D_DIR};
    for (unsigned i = 0; i < count_of(outs); i++) pio_gpio_init(pio, outs[i]);
    /* Ruhezustand: alle 245 aus, U16 Bus → Pico, /PHI0_OUT high */
    uint32_t mask = 1u << PIN_PHI0N | 1u << PIN_OE_AL | 1u << PIN_OE_AH | 1u << PIN_OE_D | 1u << PIN_D_DIR;
    pio_sm_set_pins_with_mask(pio, BUS_SM, mask, mask);
    pio_sm_set_pindirs_with_mask(pio, BUS_SM, mask | 0, mask | 0x1FFu);   /* PD0–7, R/W Eingang */
    /* PD0–7 und R/W ohne Synchronisierer: spart 2 Systemtakte, die Signale sind beim Abtasten stabil */
    pio->input_sync_bypass |= 0x1FFu << PIN_PD0;

    pio_sm_init(pio, BUS_SM, off + bus6502_offset_entry, &c);
    bus_set_clock(hz);
    pio_sm_set_enabled(pio, BUS_SM, true);
}

/* ---------------------------------------------------------------- Kern 1 */
static void __not_in_flash_func(core1_main)(void) {
    save_and_disable_interrupts();
    PIO pio = BUS_PIO;
    io_ro_32 *rxf = &pio->rxf[BUS_SM];
    io_wo_32 *txf = &pio->txf[BUS_SM];
    io_ro_32 *fstat = &pio->fstat;
    const uint32_t rx_empty = 1u << (PIO_FSTAT_RXEMPTY_LSB + BUS_SM);
    bf_regs *r = &g_regs;
    for (;;) {
        while (*fstat & rx_empty) {}
        uint32_t w = *rxf >> 15;               /* Bit 0–15 Adresse, Bit 16 R/W */
        if (w & 0x10000u) {
            uint32_t resp = 0;
            if ((w & 0xFFF0u) == 0xC000u) resp = 0x1FF00u | bf_regs_read(r, (uint8_t)w);
            *txf = resp;
        } else {
            while (*fstat & rx_empty) {}
            uint8_t d = (uint8_t)(*rxf >> 24);
            if ((w & 0xFFF0u) == 0xC000u) bf_regs_write(r, (uint8_t)w, d);
        }
    }
}

void bus_start_core1(void) { multicore_launch_core1(core1_main); }
