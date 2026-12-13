/* Bitfang 65 – Pinbelegung des RP2350B (WeAct Core), siehe docs/schaltung.md Abschnitt 3.
 * Lizenz: MIT. */
#ifndef BF_BOARD_H
#define BF_BOARD_H

#define PIN_PD0       0    /* PD0–PD7: über U14/U15/U16 nacheinander A0–7, A8–15, D0–7 */
#define PIN_RW        8    /* R/W des 6502, direkt (5-V-fest) */
#define PIN_PHI0N     9    /* /PHI0_OUT, wird im 74ACT04 zu PHI0 */
#define PIN_OE_AL    10    /* U14 /OE: A0–A7 */
#define PIN_OE_AH    11    /* U15 /OE: A8–A15 */
#define PIN_HSTX0    12    /* 12–19: DVI über HSTX */
#define PIN_OE_D     20    /* U16 /OE: Datenbus */
#define PIN_D_DIR    21    /* U16 DIR: 1 = Bus → Pico, 0 = Pico treibt den Bus */
#define PIN_SDA      22    /* I²C1 zum MCP23017 */
#define PIN_SCL      23    /* hat 5,1 kΩ Pull-up und die Taste KEY auf dem WeAct-Board */
#define PIN_INH      24    /* /INH zum CPLD (low = Pico beantwortet den Lesezugriff) */
#define PIN_RDY      25    /* über SN7407 an RDY; Board-LED; high = CPU läuft */
#define PIN_IRQ      26    /* über SN7407 an /IRQ; high = frei */
#define PIN_NMI      27    /* über SN7407 an /NMI; high = frei */
#define PIN_KB_SER   28    /* 74HCT595 (Tastatur-Einspeisung C64) */
#define PIN_KB_SRCLK 29
#define PIN_KB_RCLK  30
#define PIN_AUDIO    31    /* Ton-PWM */
#define PIN_SD_MISO  32    /* SPI0 */
#define PIN_SD_CS    33
#define PIN_SD_SCK   34
#define PIN_SD_MOSI  35
#define PIN_ESP_TX   36    /* UART1 zum ESP32-C3 */
#define PIN_ESP_RX   37
#define PIN_USB_DP   38    /* PIO-USB, D− = 39 */
#define PIN_ADC_L    40
#define PIN_ADC_R    41
#define PIN_CVBS0    42    /* 42–45 Cinch-Bild-DAC */
#define PIN_TOD      46    /* 50/60 Hz an die CIAs */

/* MCP23017 an I²C1, Adresse 0x20 */
#define MCP_ADDR     0x20
/* Port A */
#define MCPA_TCK     0
#define MCPA_TMS     1
#define MCPA_TDI     2
#define MCPA_TDO     3     /* Eingang */
#define MCPA_RESET   4     /* low = /RESET aktiv (über SN7407) */
#define MCPA_MENU    5     /* Taste MENÜ nach GND */
#define MCPA_RESTORE 6     /* Taste RESTORE nach GND */
#define MCPA_SID1    7     /* Jumper JP2 nach GND = SID 1 bestückt */
/* Port B */
#define MCPB_MODE0   0     /* 0–2: Modus an den CPLD */
#define MCPB_SID2A0  3
#define MCPB_SID2A1  4
#define MCPB_SID2    5     /* Jumper JP3 nach GND = SID 2 bestückt */
#define MCPB_ESPBOOT 6
#define MCPB_LED     7     /* DISK-LED */

enum { MODE_OWN = 0, MODE_APPLE = 1, MODE_C64 = 2, MODE_PET = 3, MODE_VIC20 = 4 };

#define FW_VERSION 1       /* INFO: P1 */

#endif
