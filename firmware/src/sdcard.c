/* Bitfang 65 – SD-Karte an SPI0 (GP32–35) als Laufwerk für FatFs. Lizenz: MIT.
 * SD-Protokoll im SPI-Modus: CMD0, CMD8, ACMD41, CMD58; Blöcke zu 512 Byte. */
#include "board.h"
#include "ff.h"
#include "diskio.h"
#include "hardware/gpio.h"
#include "hardware/spi.h"
#include "pico/time.h"

#define SD_SPI spi0

static volatile DSTATUS stat = STA_NOINIT;
static int block_addr;      /* 1 = SDHC/SDXC (Blockadressen), 0 = SDSC (Byteadressen) */

static inline void cs(int on) { gpio_put(PIN_SD_CS, on ? 0 : 1); }
static inline uint8_t xfer(uint8_t v) { uint8_t r; spi_write_read_blocking(SD_SPI, &v, &r, 1); return r; }

static int wait_ready(uint32_t ms) {
    absolute_time_t t = make_timeout_time_ms(ms);
    do { if (xfer(0xFF) == 0xFF) return 1; } while (absolute_time_diff_us(get_absolute_time(), t) > 0);
    return 0;
}

static void deselect(void) { cs(0); xfer(0xFF); }
static int select_card(void) { cs(1); xfer(0xFF); if (wait_ready(500)) return 1; deselect(); return 0; }

static uint8_t cmd(uint8_t c, uint32_t arg) {
    if (c & 0x80) {                         /* ACMD = CMD55 + CMD */
        c &= 0x7F;
        uint8_t r = cmd(55, 0);
        if (r > 1) return r;
    }
    if (c != 12) { deselect(); if (!select_card()) return 0xFF; }
    uint8_t crc = c == 0 ? 0x95 : c == 8 ? 0x87 : 0x01;
    uint8_t b[6] = {(uint8_t)(0x40 | c), (uint8_t)(arg >> 24), (uint8_t)(arg >> 16), (uint8_t)(arg >> 8), (uint8_t)arg, crc};
    spi_write_blocking(SD_SPI, b, 6);
    if (c == 12) xfer(0xFF);
    uint8_t r;
    int n = 10;
    do r = xfer(0xFF); while ((r & 0x80) && --n);
    return r;
}

static int rx_block(uint8_t *buf, unsigned n) {
    absolute_time_t t = make_timeout_time_ms(200);
    uint8_t tok;
    do tok = xfer(0xFF); while (tok == 0xFF && absolute_time_diff_us(get_absolute_time(), t) > 0);
    if (tok != 0xFE) return 0;
    static const uint8_t ff[512] = {[0 ... 511] = 0xFF};
    spi_write_read_blocking(SD_SPI, ff, buf, n);
    xfer(0xFF); xfer(0xFF);                 /* CRC */
    return 1;
}

static int tx_block(const uint8_t *buf, uint8_t token) {
    if (!wait_ready(500)) return 0;
    xfer(token);
    if (token == 0xFD) return 1;            /* Ende Mehrfachschreiben */
    spi_write_blocking(SD_SPI, buf, 512);
    xfer(0xFF); xfer(0xFF);
    return (xfer(0xFF) & 0x1F) == 0x05;
}

DSTATUS disk_initialize(BYTE pdrv) {
    if (pdrv) return STA_NOINIT;
    spi_init(SD_SPI, 400 * 1000);
    gpio_set_function(PIN_SD_MISO, GPIO_FUNC_SPI);
    gpio_set_function(PIN_SD_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_SD_MOSI, GPIO_FUNC_SPI);
    gpio_pull_up(PIN_SD_MISO);
    gpio_init(PIN_SD_CS);
    gpio_put(PIN_SD_CS, 1);
    gpio_set_dir(PIN_SD_CS, GPIO_OUT);

    for (int i = 0; i < 10; i++) xfer(0xFF);  /* 80 Takte mit CS high */
    stat = STA_NOINIT;
    block_addr = 0;
    if (cmd(0, 0) == 1) {
        absolute_time_t t = make_timeout_time_ms(1000);
        if (cmd(8, 0x1AA) == 1) {           /* SD v2 */
            uint8_t ocr[4];
            for (int i = 0; i < 4; i++) ocr[i] = xfer(0xFF);
            if (ocr[2] == 0x01 && ocr[3] == 0xAA) {
                while (absolute_time_diff_us(get_absolute_time(), t) > 0 && cmd(0x80 | 41, 1u << 30)) {}
                if (absolute_time_diff_us(get_absolute_time(), t) > 0 && cmd(58, 0) == 0) {
                    for (int i = 0; i < 4; i++) ocr[i] = xfer(0xFF);
                    block_addr = (ocr[0] & 0x40) != 0;
                    stat = 0;
                }
            }
        } else {                            /* SD v1 */
            while (absolute_time_diff_us(get_absolute_time(), t) > 0 && cmd(0x80 | 41, 0)) {}
            if (absolute_time_diff_us(get_absolute_time(), t) > 0 && cmd(16, 512) == 0) stat = 0;
        }
    }
    deselect();
    if (!stat) spi_set_baudrate(SD_SPI, 25 * 1000 * 1000);
    return stat;
}

DSTATUS disk_status(BYTE pdrv) { return pdrv ? STA_NOINIT : stat; }

DRESULT disk_read(BYTE pdrv, BYTE *buf, LBA_t sector, UINT count) {
    if (pdrv || !count) return RES_PARERR;
    if (stat & STA_NOINIT) return RES_NOTRDY;
    uint32_t a = block_addr ? (uint32_t)sector : (uint32_t)sector * 512;
    if (count == 1) {
        if (cmd(17, a) == 0 && rx_block(buf, 512)) count = 0;
    } else if (cmd(18, a) == 0) {
        do { if (!rx_block(buf, 512)) break; buf += 512; } while (--count);
        cmd(12, 0);
    }
    deselect();
    return count ? RES_ERROR : RES_OK;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buf, LBA_t sector, UINT count) {
    if (pdrv || !count) return RES_PARERR;
    if (stat & STA_NOINIT) return RES_NOTRDY;
    uint32_t a = block_addr ? (uint32_t)sector : (uint32_t)sector * 512;
    if (count == 1) {
        if (cmd(24, a) == 0 && tx_block(buf, 0xFE)) count = 0;
    } else {
        cmd(0x80 | 23, count);
        if (cmd(25, a) == 0) {
            do { if (!tx_block(buf, 0xFC)) break; buf += 512; } while (--count);
            if (!tx_block(0, 0xFD)) count = 1;
        }
    }
    deselect();
    return count ? RES_ERROR : RES_OK;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE c, void *buf) {
    (void)buf;
    if (pdrv) return RES_PARERR;
    if (stat & STA_NOINIT) return RES_NOTRDY;
    if (c == CTRL_SYNC) { int ok = select_card(); deselect(); return ok ? RES_OK : RES_ERROR; }
    return RES_PARERR;
}
