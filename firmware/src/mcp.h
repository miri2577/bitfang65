/* Bitfang 65 – MCP23017 (Modus, /RESET, Tasten, Jumper). Lizenz: MIT. */
#ifndef BF_MCP_H
#define BF_MCP_H
#include <stdint.h>

#define MCP_IN_MENU    1
#define MCP_IN_RESTORE 2
#define MCP_IN_SID1    4   /* Jumper gesteckt = SID bestückt */
#define MCP_IN_SID2    8

int mcp_init(void);            /* hält /RESET aktiv, Modus 0; 0 = Baustein antwortet nicht */
int mcp_present(void);
void mcp_reset(int active);
void mcp_mode(int mode);
void mcp_led(int on);
uint8_t mcp_inputs(void);      /* MCP_IN_…, gedrückt/gesteckt = 1 */

#endif
