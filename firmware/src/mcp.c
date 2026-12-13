/* Bitfang 65 – MCP23017 an I²C1: Modus, /RESET, Tasten, Jumper, DISK-LED. Lizenz: MIT. */
#include "mcp.h"
#include "board.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"

#define IODIRA 0x00
#define IODIRB 0x01
#define GPPUA  0x0C
#define GPPUB  0x0D
#define GPIOA  0x12
#define GPIOB  0x13
#define OLATA  0x14
#define OLATB  0x15

static uint8_t olat_a, olat_b;
static int present;

static int wr(uint8_t reg, uint8_t v) {
    uint8_t b[2] = {reg, v};
    return i2c_write_timeout_us(i2c1, MCP_ADDR, b, 2, false, 2000) == 2;
}

static int rd(uint8_t reg, uint8_t *v) {
    if (i2c_write_timeout_us(i2c1, MCP_ADDR, &reg, 1, true, 2000) != 1) return 0;
    return i2c_read_timeout_us(i2c1, MCP_ADDR, v, 1, false, 2000) == 1;
}

int mcp_init(void) {
    i2c_init(i2c1, 400 * 1000);
    gpio_set_function(PIN_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL, GPIO_FUNC_I2C);
    /* Pull-ups 4,7 kΩ sind auf der Platine */

    olat_a = 1u << MCPA_TCK | 1u << MCPA_TMS;          /* /RESET (Bit 4) low = Reset aktiv */
    olat_b = MODE_OWN << MCPB_MODE0;
    present = wr(OLATA, olat_a) && wr(OLATB, olat_b) &&
              /* 1 = Eingang: TDO, Tasten, Jumper */
              wr(IODIRA, 1u << MCPA_TDO | 1u << MCPA_MENU | 1u << MCPA_RESTORE | 1u << MCPA_SID1) &&
              wr(IODIRB, 1u << MCPB_SID2) &&
              wr(GPPUA, 1u << MCPA_MENU | 1u << MCPA_RESTORE | 1u << MCPA_SID1) &&
              wr(GPPUB, 1u << MCPB_SID2);
    return present;
}

int mcp_present(void) { return present; }

void mcp_reset(int active) {
    if (active) olat_a &= (uint8_t)~(1u << MCPA_RESET);
    else olat_a |= 1u << MCPA_RESET;
    wr(OLATA, olat_a);
}

void mcp_mode(int mode) {
    olat_b = (uint8_t)((olat_b & ~(7u << MCPB_MODE0)) | (unsigned)(mode & 7) << MCPB_MODE0);
    wr(OLATB, olat_b);
}

void mcp_led(int on) {
    if (on) olat_b |= 1u << MCPB_LED;
    else olat_b &= (uint8_t)~(1u << MCPB_LED);
    wr(OLATB, olat_b);
}

uint8_t mcp_inputs(void) {
    uint8_t a = 0xFF, b = 0xFF, r = 0;
    if (!present || !rd(GPIOA, &a) || !rd(GPIOB, &b)) return 0;
    if (!(a & 1u << MCPA_MENU)) r |= MCP_IN_MENU;
    if (!(a & 1u << MCPA_RESTORE)) r |= MCP_IN_RESTORE;
    if (!(a & 1u << MCPA_SID1)) r |= MCP_IN_SID1;
    if (!(b & 1u << MCPB_SID2)) r |= MCP_IN_SID2;
    return r;
}
