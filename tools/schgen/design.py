"""Bitfang 65 – Schaltung als Daten. Jede Zeile: Bauteil, Symbol, Wert, Pin → Netz.

Netznamen mit führendem '/' werden als aktiv-low (~{...}) ausgegeben.
None = Pin bewusst unbeschaltet (No-Connect).
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
KICAD_SYM = os.environ.get('KICAD_SYMBOL_DIR', r'E:/KiCad/share/kicad/symbols')
PROJECT = 'bitfang65'
REV = 'C'
DATE = '2026-12-03'
LIBS = {n: os.path.join(KICAD_SYM, n + '.kicad_sym') for n in (
    'Device', 'power', 'Connector', 'Connector_Generic', 'Switch', 'Jumper', 'Audio', 'Memory_RAM', 'Memory_Flash',
    '74xx', '4xxx', 'Interface_Expansion', 'Interface_UART', 'Amplifier_Operational', 'Regulator_Switching',
    'Regulator_Linear', 'CPLD_Microchip', 'Oscillator')}
LIBS['bitfang65'] = os.path.join(HERE, '..', '..', 'hardware', 'bitfang65.kicad_sym')

SHEETS = [('cpu', 'CPU, CPLD, Speicher'), ('pico', 'Chipsatz RP2350B'), ('io', 'Ein-/Ausgabe'),
          ('ton', 'Ton'), ('bild', 'Bild, SD, USB'), ('strom', 'Versorgung, Erweiterung')]
POWER_NETS = {'+5V', '+3V3', '+12V', '+9V', '+15V', 'GND', 'VBUS'}

FP = dict(
    R='Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal',
    C='Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm',
    CP='Capacitor_THT:CP_Radial_D6.3mm_P2.50mm',
    CPB='Capacitor_THT:CP_Radial_D10.0mm_P5.00mm',
    DIP14='Package_DIP:DIP-14_W7.62mm_Socket', DIP16='Package_DIP:DIP-16_W7.62mm_Socket',
    DIP20='Package_DIP:DIP-20_W7.62mm_Socket', DIP28N='Package_DIP:DIP-28_W7.62mm_Socket',
    DIP32='Package_DIP:DIP-32_W15.24mm_Socket', DIP40='Package_DIP:DIP-40_W15.24mm_Socket',
    DIP8='Package_DIP:DIP-8_W7.62mm_Socket',
    J2='Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical',
    J3='Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical',
)


def L(n):
    if n is None:
        return None
    return '~{' + n[1:] + '}' if n.startswith('/') else n


class Part:
    def __init__(self, sheet, ref, lib_id, value, nets, fp='', desc=''):
        self.sheet, self.ref, self.lib_id, self.value = sheet, ref, lib_id, value
        self.nets = {str(k): L(v) for k, v in nets.items()}
        self.fp, self.desc = fp, desc


PARTS = []
_count = {}
SHEET = ['cpu']


def sheet(name):
    SHEET[0] = name


def ref(prefix):
    _count[prefix] = _count.get(prefix, 0) + 1
    return f'{prefix}{_count[prefix]}'


def P(r, lib, value, nets, fp='', desc=''):
    if r[-1].isalpha() or r.startswith('#'):
        r = ref(r)
    PARTS.append(Part(SHEET[0], r, lib, value, nets, fp, desc))
    return r


def R(value, a, b):
    return P('R', 'Device:R', value, {1: a, 2: b}, FP['R'])


def C(value, a, b='GND'):
    return P('C', 'Device:C', value, {1: a, 2: b}, FP['C'])


def CP(value, plus, minus='GND', big=False):
    return P('C', 'Device:C_Polarized', value, {1: plus, 2: minus}, FP['CPB' if big else 'CP'])


def dec(net='+5V', n=1):
    for _ in range(n):
        C('100n', net)


def jumper3(r, a, common, b, value):
    """Jumper_3_Bridged12: Standard verbindet A–Mitte."""
    return P(r, 'Jumper:Jumper_3_Bridged12', value, {1: a, 2: common, 3: b}, FP['J3'])


def jumper2(r, a, b, value):
    return P(r, 'Jumper:Jumper_2_Open', value, {1: a, 2: b}, FP['J2'])


A = [f'A{i}' for i in range(16)]
D = [f'D{i}' for i in range(8)]
PD = [f'PD{i}' for i in range(8)]

# ───────────────────────────── CPU, CPLD, Speicher ─────────────────────────────
sheet('cpu')
cpu = {37: 'PHI0', 40: '/RESET', 2: 'RDY', 4: '/IRQ', 6: '/NMI', 38: 'SO', 34: 'R/W', 7: 'SYNC', 3: None,
       39: 'PHI2', 8: '+5V', 1: 'GND', 21: 'GND'}
cpu.update({9 + i: A[i] for i in range(12)})
cpu.update({22 + i: A[12 + i] for i in range(4)})
cpu.update({33 - i: D[i] for i in range(8)})
P('U1', 'bitfang65:6502', '6502A', cpu, FP['DIP40'], 'NMOS 6502, für Turbo 6502A/B')
dec()
R('3k3', 'RDY', '+5V')
R('3k3', '/IRQ', '+5V')
R('3k3', '/NMI', '+5V')
R('4k7', 'SO', '+5V')
R('4k7', '/RESET', '+5V')

# 74ACT04: Takt (schnell: PHI2B höchstens ~20 ns hinter PHI2, siehe docs/timing.md) und Pegel ESP → ACIA
P('U21', '74xx:74HCT04', '74ACT04', {1: '/PHI0_OUT', 2: 'PHI0_DRV', 3: 'PHI2', 4: '/PHI2', 5: '/PHI2', 6: 'PHI2B_DRV',
                                       9: 'ESP_TX', 8: '/ESP_TX', 11: '/ESP_TX', 10: 'ESP_TX5', 13: 'GND', 12: None,
                                       7: 'GND', 14: '+5V'}, FP['DIP14'])
dec()
R('33', 'PHI0_DRV', 'PHI0')      # Serienwiderstände gegen Überschwingen der ACT-Flanken
R('33', 'PHI2B_DRV', 'PHI2B')

P('U25', 'bitfang65:DS1813', 'DS1813-5', {2: '+5V', 3: 'GND', 1: '/RESET'})
P('SW', 'Switch:SW_Push', 'RESET', {1: '/RESET', 2: 'GND'}, 'Button_Switch_THT:SW_PUSH_6mm')

# CPLD ATF1508AS-10JU84: Pinzuordnung vorläufig, wird beim Routen optimiert
cpld = {3: '+5V', 43: '+5V'}
cpld.update({p: '+5V' for p in (13, 26, 38, 53, 66, 78)})
cpld.update({p: 'GND' for p in (7, 19, 32, 42, 47, 59, 72, 82)})
cpld.update({14: 'CPLD_TDI', 23: 'CPLD_TMS', 62: 'CPLD_TCK', 71: 'CPLD_TDO'})
cpld.update({83: 'PHI2B', 2: '/PHI0_OUT', 1: '/RESET', 84: '/INH'})   # GCLK2: Takt endet vor PHI2
io = [4, 5, 6, 8, 9, 10, 11, 12, 15, 16, 17, 18, 20, 21, 22, 24, 25, 27, 28, 29, 30, 31, 33, 34, 35, 36, 37, 39,
      40, 41, 44, 45, 46, 48, 49, 50, 51, 52, 54, 55, 56, 57, 58, 60, 61, 63, 64, 65, 67, 68, 69, 70, 73, 74, 75,
      76, 77, 79, 80, 81]
assert len(io) == 60
cpld_sig = A + ['R/W', 'D0', 'D1', 'D2', 'MODE0', 'MODE1', 'MODE2', 'SID2_ADR0', 'SID2_ADR1',
                '/RAM_CE', '/RAM_OE', '/RAM_WE', 'RAM_A16', 'RAM_A17', 'RAM_A18',
                '/ROM_CE', '/ROM_OE', '/ROM_WE', 'ROM_A14', 'ROM_A15', 'ROM_A16', 'ROM_A17', 'ROM_A18',
                '/CS_CIA1', '/CS_CIA2', '/CS_VIA1', '/CS_VIA2', '/CS_ACIA', '/CS_SID1', '/CS_SID2',
                '/EXP0', '/EXP1', '/EXP2', '/EXP3']
for pin, sig in zip(io, cpld_sig + [None] * (60 - len(cpld_sig))):
    cpld[pin] = sig
P('U2', 'CPLD_Microchip:ATF1508ASx-xxJx84', 'ATF1508AS-10JU84', cpld, 'Package_LCC:PLCC-84_THT-Socket',
  'CPLD: Apple-IIe-MMU, C64-PLA, Chip-Selects, Bankumschaltung')
dec(n=8)
P('J13', 'Connector_Generic:Conn_02x05_Odd_Even', 'JTAG CPLD',
  {1: 'CPLD_TCK', 2: 'GND', 3: 'CPLD_TDO', 4: '+5V', 5: 'CPLD_TMS', 6: None, 7: None, 8: None, 9: 'CPLD_TDI',
   10: 'GND'}, 'Connector_IDC:IDC-Header_2x05_P2.54mm_Vertical')

# RAM AS6C4008 (512 KB); JP1 Pin 30: A17 (4008) oder CE2 = +5V (AS6C1008)
ram = {16: 'GND', 32: '+5V', 1: 'RAM_A18', 2: 'RAM_A16', 30: 'RAM_P30', 22: '/RAM_CE', 24: '/RAM_OE', 29: '/RAM_WE'}
for pin, a in {12: 0, 11: 1, 10: 2, 9: 3, 8: 4, 7: 5, 6: 6, 5: 7, 27: 8, 26: 9, 23: 10, 25: 11, 4: 12, 28: 13,
               3: 14, 31: 15}.items():
    ram[pin] = A[a]
for pin, d in {13: 0, 14: 1, 15: 2, 17: 3, 18: 4, 19: 5, 20: 6, 21: 7}.items():
    ram[pin] = D[d]
P('U3', 'Memory_RAM:AS6C4008-55PCN', 'AS6C4008-55PCN', ram, FP['DIP32'])
dec()
jumper3('JP1', 'RAM_A17', 'RAM_P30', '+5V', '4008 | 1008')

# Flash SST39SF040 (512 KB); SST39SF010A passt ohne Umbau
rom = {16: 'GND', 32: '+5V', 1: 'ROM_A18', 2: 'ROM_A16', 3: 'ROM_A15', 29: 'ROM_A14', 30: 'ROM_A17',
       22: '/ROM_CE', 24: '/ROM_OE', 31: '/ROM_WE'}
for pin, a in {12: 0, 11: 1, 10: 2, 9: 3, 8: 4, 7: 5, 6: 6, 5: 7, 27: 8, 26: 9, 23: 10, 25: 11, 4: 12,
               28: 13}.items():
    rom[pin] = A[a]
for pin, d in {13: 0, 14: 1, 15: 2, 17: 3, 18: 4, 19: 5, 20: 6, 21: 7}.items():
    rom[pin] = D[d]
P('U4', 'Memory_Flash:SST39SF040', 'SST39SF040', rom, FP['DIP32'])
dec()

# ───────────────────────────── Chipsatz RP2350B ─────────────────────────────
sheet('pico')
import customsyms  # noqa: E402

gp = {0: 'PD0', 1: 'PD1', 2: 'PD2', 3: 'PD3', 4: 'PD4', 5: 'PD5', 6: 'PD6', 7: 'PD7',
      8: 'R/W', 9: '/PHI0_OUT', 10: '/OE_AL', 11: '/OE_AH',
      12: 'HSTX_D0P', 13: 'HSTX_D0N', 14: 'HSTX_CKP', 15: 'HSTX_CKN',
      16: 'HSTX_D2P', 17: 'HSTX_D2N', 18: 'HSTX_D1P', 19: 'HSTX_D1N',
      20: '/OE_D', 21: 'D_DIR', 22: 'I2C_SDA', 23: 'I2C_SCL', 24: '/INH', 25: 'P_RDY', 26: 'P_IRQ', 27: 'P_NMI',
      28: 'KB_SER', 29: 'KB_SRCLK', 30: 'KB_RCLK', 31: 'TON_PWM',
      32: 'SD_MISO', 33: 'SD_CS', 34: 'SD_SCK', 35: 'SD_MOSI', 36: 'P_ESP_TX', 37: 'P_ESP_RX',
      38: 'USB_DP_P', 39: 'USB_DM_P', 40: 'ADC_L', 41: 'ADC_R',
      42: 'VID0', 43: 'VID1', 44: 'VID2', 45: 'VID3', 46: 'TOD', 47: None}
weact = {}
for num, (name, _) in customsyms.WEACT.items():
    if name.startswith('GP'):
        weact[num] = gp[int(name[2:])]
    else:
        weact[num] = {'VBUS': None, '5V': '+5V', 'GND': 'GND', 'VREF': None, 'EN': None, '3V3': None,
                      'RUN': 'PICO_RUN'}[name]
P('M1', 'bitfang65:WeAct_RP2350B_Core', 'WeAct RP2350B Core', weact)
P('SW', 'Switch:SW_Push', 'PICO RESET', {1: 'PICO_RUN', 2: 'GND'}, 'Button_Switch_THT:SW_PUSH_6mm')

# 3× 74LVC245 an 3,3 V: A-Seite 5-V-Bus, B-Seite gemeinsamer Pico-Bus PD0–7
for r, src, oe, dirn in (('U14', A[:8], '/OE_AL', '+3V3'), ('U15', A[8:], '/OE_AH', '+3V3'),
                         ('U16', D, '/OE_D', 'D_DIR')):
    nets = {1: dirn, 10: 'GND', 19: oe, 20: '+3V3'}
    nets.update({2 + i: src[i] for i in range(8)})
    nets.update({18 - i: PD[i] for i in range(8)})
    P(r, '74xx:74HC245', '74LVC245A', nets, FP['DIP20'])
    dec('+3V3')

# MCP23017: 16 langsame Pins
P('U17', 'Interface_Expansion:MCP23017x-x-SP', 'MCP23017-E/SP',
  {21: 'CPLD_TCK', 22: 'CPLD_TMS', 23: 'CPLD_TDI', 24: 'TDO_3V3', 25: 'MCP_RESET', 26: 'BTN_MENU',
   27: 'RESTORE', 28: 'SID1_PRESENT', 1: 'MODE0', 2: 'MODE1', 3: 'MODE2', 4: 'SID2_ADR0', 5: 'SID2_ADR1',
   6: 'SID2_PRESENT', 7: 'ESP_BOOT', 8: 'LED_DISK', 9: '+3V3', 10: 'GND', 12: 'I2C_SCL', 13: 'I2C_SDA',
   15: 'GND', 16: 'GND', 17: 'GND', 18: '+3V3', 19: None, 20: None}, FP['DIP28N'])
dec('+3V3')
R('4k7', 'I2C_SDA', '+3V3')
R('4k7', 'I2C_SCL', '+3V3')
R('10k', 'CPLD_TDO', 'TDO_3V3')       # Teiler 5 V → 3,3 V
R('20k', 'TDO_3V3', 'GND')
R('1k', 'LED_DISK', 'LED_DISK_A')
P('D', 'Device:LED', 'DISK grün', {2: 'LED_DISK_A', 1: 'GND'}, 'LED_THT:LED_D3.0mm')
P('SW', 'Switch:SW_Push', 'MENÜ', {1: 'BTN_MENU', 2: 'GND'}, 'Button_Switch_THT:SW_PUSH_6mm')
P('SW', 'Switch:SW_Push', 'RESTORE', {1: 'RESTORE', 2: 'GND'}, 'Button_Switch_THT:SW_PUSH_6mm')

# Tastatur-Einspeisung: 74HCT595 → SN7407 → CIA1 PB0–7; dazu RDY/IRQ/NMI/RESET
P('U18', '74xx:74HCT595', '74HCT595', {14: 'KB_SER', 11: 'KB_SRCLK', 12: 'KB_RCLK', 13: 'GND', 10: '+5V',
                                       15: 'KB_Q0', 1: 'KB_Q1', 2: 'KB_Q2', 3: 'KB_Q3', 4: 'KB_Q4', 5: 'KB_Q5',
                                       6: 'KB_Q6', 7: 'KB_Q7', 9: None, 8: 'GND', 16: '+5V'}, FP['DIP16'])
dec()
P('U19', '74xx:74LS07', 'SN7407N', {1: 'KB_Q0', 2: 'CIA1_PB0', 3: 'KB_Q1', 4: 'CIA1_PB1', 5: 'KB_Q2',
                                    6: 'CIA1_PB2', 9: 'KB_Q3', 8: 'CIA1_PB3', 11: 'KB_Q4', 10: 'CIA1_PB4',
                                    13: 'KB_Q5', 12: 'CIA1_PB5', 7: 'GND', 14: '+5V'}, FP['DIP14'])
dec()
P('U20', '74xx:74LS07', 'SN7407N', {1: 'KB_Q6', 2: 'CIA1_PB6', 3: 'KB_Q7', 4: 'CIA1_PB7', 5: 'P_RDY',
                                    6: 'RDY', 9: 'P_IRQ', 8: '/IRQ', 11: 'P_NMI', 10: '/NMI',
                                    13: 'MCP_RESET', 12: '/RESET', 7: 'GND', 14: '+5V'}, FP['DIP14'])
dec()

# ───────────────────────────── Ein-/Ausgabe ─────────────────────────────
sheet('io')


def bus6526(pre, cs):
    n = {22: 'R/W', 23: cs, 25: 'PHI2B', 34: '/RESET', 20: '+5V', 1: 'GND'}
    n.update({33 - i: D[i] for i in range(8)})
    n.update({38 - i: A[i] for i in range(4)})
    return n


cia1 = bus6526('CIA1', '/CS_CIA1')
cia1.update({21: '/IRQ', 19: 'TOD', 18: None, 24: 'CIA1_FLAG', 39: 'CIA1_SP', 40: 'CIA1_CNT'})
cia1.update({2 + i: f'CIA1_PA{i}' for i in range(8)})
cia1.update({10 + i: f'CIA1_PB{i}' for i in range(8)})
P('U5', 'bitfang65:6526', '6526 CIA1', cia1, FP['DIP40'])
dec()
for s in ('CIA1_FLAG', 'CIA1_SP', 'CIA1_CNT'):
    R('3k3', s, '+5V')

cia2 = bus6526('CIA2', '/CS_CIA2')
cia2.update({21: '/NMI', 19: 'TOD', 18: 'CIA2_PC', 24: 'CIA2_FLAG', 39: 'CIA2_SP', 40: 'CIA2_CNT'})
cia2.update({2 + i: f'CIA2_PA{i}' for i in range(8)})
cia2.update({10 + i: f'CIA2_PB{i}' for i in range(8)})
P('U6', 'bitfang65:6526', '6526 CIA2', cia2, FP['DIP40'])
dec()
for s in ('CIA2_FLAG', 'CIA2_SP', 'CIA2_CNT'):
    R('3k3', s, '+5V')
up = {1: '+5V', 2: 'GND', 23: '+5V', 24: 'GND', 3: 'CIA2_PC', 4: 'CIA2_FLAG', 5: 'CIA2_SP', 6: 'CIA2_CNT'}
up.update({7 + i: f'CIA2_PA{i}' for i in range(8)})
up.update({15 + i: f'CIA2_PB{i}' for i in range(8)})
P('J10', 'Connector_Generic:Conn_02x12_Odd_Even', 'Userport CIA2', up,
  'Connector_PinHeader_2.54mm:PinHeader_2x12_P2.54mm_Vertical')


def via(r, cs, irq='/IRQ'):
    n = {22: 'R/W', 24: '+5V', 23: cs, 25: 'PHI2B', 34: '/RESET', 21: irq, 20: '+5V', 1: 'GND'}
    n.update({33 - i: D[i] for i in range(8)})
    n.update({38 - i: A[i] for i in range(4)})
    return n


v1 = via('U7', '/CS_VIA1')
v1.update({2 + i: f'VIA1_PA{i}' for i in range(8)})
v1.update({10 + i: f'VIA1_PB{i}' for i in range(8)})
v1.update({40: 'VIA1_CA1', 39: 'VIA1_CA2', 18: 'VIA1_CB1', 19: 'VIA1_CB2'})
P('U7', 'bitfang65:W65C22N', 'W65C22N VIA1', v1, FP['DIP40'])
dec()
up = {1: '+5V', 2: 'GND', 23: '+5V', 24: 'GND', 3: 'VIA1_CA1', 4: 'VIA1_CA2', 5: 'VIA1_CB1', 6: 'VIA1_CB2'}
up.update({7 + i: f'VIA1_PA{i}' for i in range(8)})
up.update({15 + i: f'VIA1_PB{i}' for i in range(8)})
P('J11', 'Connector_Generic:Conn_02x12_Odd_Even', 'Userport VIA1', up,
  'Connector_PinHeader_2.54mm:PinHeader_2x12_P2.54mm_Vertical')

v2 = via('U8', '/CS_VIA2')
v2.update({2 + i: f'YM_DA{i}' for i in range(8)})
v2.update({10: 'YM_BC1', 11: 'YM_BDIR', 12: '/YM_RESET'})
v2.update({13 + i: None for i in range(5)})
v2.update({40: None, 39: None, 18: None, 19: None})
P('U8', 'bitfang65:W65C22N', 'W65C22N VIA2', v2, FP['DIP40'])
dec()
R('10k', '/YM_RESET', '+5V')

# ACIA + MAX232 + ESP32-C3
acia = {18 + i: D[i] for i in range(8)}
acia.update({13: 'A0', 14: 'A1', 28: 'R/W', 2: '+5V', 3: '/CS_ACIA', 27: 'PHI2B', 4: '/RESET', 26: '/IRQ',
             15: '+5V', 1: 'GND', 6: 'ACIA_CLK', 7: None, 5: None, 10: 'ACIA_TXD', 12: 'ACIA_RXD',
             8: '/ACIA_RTS', 9: '/ACIA_CTS', 11: None, 16: 'GND', 17: 'GND'})
P('U9', 'bitfang65:W65C51N', 'W65C51N', acia, FP['DIP28N'].replace('W7.62', 'W15.24'))
dec()
P('X1', 'Oscillator:CXO_DIP8', '1,8432 MHz', {1: None, 4: 'GND', 5: 'ACIA_CLK', 8: '+5V'},
  'Oscillator:Oscillator_DIP-8')
dec()
P('U23', 'Interface_UART:MAX232', 'MAX232', {1: 'MAX_C1P', 3: 'MAX_C1N', 4: 'MAX_C2P', 5: 'MAX_C2N',
                                            2: 'MAX_VSP', 6: 'MAX_VSN', 11: 'ACIA_TXD', 14: 'RS_TXD',
                                            13: 'RS_RXD', 12: 'MAX_RXD', 10: '/ACIA_RTS', 7: 'RS_RTS',
                                            8: 'RS_CTS', 9: 'MAX_CTS', 15: 'GND', 16: '+5V'}, FP['DIP16'])
dec()
CP('1u', 'MAX_C1P', 'MAX_C1N')
CP('1u', 'MAX_C2P', 'MAX_C2N')
CP('1u', 'MAX_VSP', '+5V')
CP('1u', 'GND', 'MAX_VSN')
P('J6', 'Connector:DE9_Pins', 'RS-232', {1: None, 2: 'RS_RXD', 3: 'RS_TXD', 4: None, 5: 'GND', 6: None,
                                         7: 'RS_RTS', 8: 'RS_CTS', 9: None},
  'Connector_Dsub:DSUB-9_Pins_Horizontal_P2.77x2.84mm_EdgePinOffset4.94mm_Housed_MountingHolesOffset4.94mm')
jumper3('JP10', 'MAX_RXD', 'ACIA_RXD', 'ESP_TX5', 'RxD: RS232 | WLAN')
jumper3('JP11', 'MAX_CTS', '/ACIA_CTS', 'GND', 'CTS: RS232 | fest')

P('M2', 'bitfang65:ESP32C3_SuperMini', 'ESP32-C3 SuperMini',
  {1: '+5V', 2: 'GND', 3: None, 4: 'P_ESP_RX', 5: 'P_ESP_TX', 6: None, 7: None, 8: None, 9: None, 10: None,
   11: None, 12: None, 13: 'ESP_BOOT', 14: None, 15: 'ESP_RX', 16: 'ESP_TX'})
R('2k2', 'ACIA_TXD', 'ESP_RX')     # Teiler 5 V → 3,0 V
R('3k3', 'ESP_RX', 'GND')

# C64-Tastatur, Joysticks, Paddles
kb = {1: 'GND', 2: None, 3: 'RESTORE', 4: '+5V', 5: 'CIA1_PB3', 6: 'CIA1_PB6', 7: 'CIA1_PB5', 8: 'CIA1_PB4',
      9: 'CIA1_PB7', 10: 'CIA1_PB2', 11: 'CIA1_PB1', 12: 'CIA1_PB0', 13: 'CIA1_PA0', 14: 'CIA1_PA6',
      15: 'CIA1_PA5', 16: 'CIA1_PA4', 17: 'CIA1_PA3', 18: 'CIA1_PA2', 19: 'CIA1_PA1', 20: 'CIA1_PA7'}
P('J3', 'Connector:Conn_01x20_Pin', 'C64-Tastatur', kb,
  'Connector_PinHeader_2.54mm:PinHeader_1x20_P2.54mm_Vertical')
for j, port, potx, poty in (('J4', 'CIA1_PB', 'J1_POTX', 'J1_POTY'), ('J5', 'CIA1_PA', 'J2_POTX', 'J2_POTY')):
    P(j, 'Connector:DE9_Pins', f'Joystick {j[1]}' if j == 'J4' else 'Joystick 2',
      {1: f'{port}0', 2: f'{port}1', 3: f'{port}2', 4: f'{port}3', 5: poty, 6: f'{port}4', 7: 'JOY_5V',
       8: 'GND', 9: potx},
      'Connector_Dsub:DSUB-9_Pins_Horizontal_P2.77x2.84mm_EdgePinOffset4.94mm_Housed_MountingHolesOffset4.94mm')
P('F', 'Device:Polyfuse', '500 mA', {1: '+5V', 2: 'JOY_5V'}, 'Fuse:Fuse_Bourns_MF-RG500')
P('U22', '4xxx:4066', '74HC4066', {1: 'J1_POTX', 2: 'POTX1', 13: 'CIA1_PA6', 3: 'J1_POTY', 4: 'POTY1',
                                   5: 'CIA1_PA6', 8: 'J2_POTX', 9: 'POTX1', 6: 'CIA1_PA7', 11: 'J2_POTY',
                                   10: 'POTY1', 12: 'CIA1_PA7', 7: 'GND', 14: '+5V'}, FP['DIP14'])
dec()

# ───────────────────────────── Ton ─────────────────────────────
sheet('ton')
for r, cs, vdd, out, pres, jv, jf in (('U11', '/CS_SID1', 'SID1_VDD', 'SID1_OUT', 'SID1_PRESENT', 'JP4', 'JP6'),
                                      ('U12', '/CS_SID2', 'SID2_VDD', 'SID2_OUT', 'SID2_PRESENT', 'JP5', 'JP8')):
    n = {15 + i: D[i] for i in range(8)}
    n.update({9 + i: A[i] for i in range(5)})
    s = r[-1]
    sid = 'SID1' if r == 'U11' else 'SID2'
    n.update({7: 'R/W', 8: cs, 6: 'PHI2B', 5: '/RESET', 25: '+5V', 28: vdd, 14: 'GND',
              1: f'{sid}_C1A', 2: f'{sid}_C1B', 3: f'{sid}_C2A', 4: f'{sid}_C2B',
              24: 'POTX1' if sid == 'SID1' else None, 23: 'POTY1' if sid == 'SID1' else None,
              26: f'{sid}_EXT', 27: out})
    P(r, 'bitfang65:SID', '6581/8580', n, 'Package_DIP:DIP-28_W15.24mm_Socket', f'{sid}, nachrüstbar')
    dec()
    C('100n', vdd)
    jumper3(jv, '+12V', vdd, '+9V', '12 V 6581 | 9 V 8580')
    C('470p', f'{sid}_C1A', f'{sid}_C1B')
    C('470p', f'{sid}_C2A', f'{sid}_C2B')
    C('22n', f'{sid}_C1A', f'{sid}_F1')
    C('22n', f'{sid}_C2A', f'{sid}_F2')
    jumper2(jf, f'{sid}_F1', f'{sid}_C1B', '8580 Filter 1')
    jumper2(f'JP{int(jf[2:]) + 1}', f'{sid}_F2', f'{sid}_C2B', '8580 Filter 2')
    R('1k', out, 'GND')
    C('100n', f'{sid}_EXT', 'AUDIO_IN')   # wie C64: Ton vom Erweiterungsport durchs SID-Filter
    jumper2('JP2' if sid == 'SID1' else 'JP3', pres, 'GND', f'{sid} bestückt')

P('U10', 'Audio:YM2149', 'YM2149F', {1: 'GND', 40: '+5V', 3: 'YM_A', 4: 'YM_B', 38: 'YM_C', 22: 'PHI2B',
                                     23: '/YM_RESET', 24: 'GND', 25: '+5V', 26: None, 27: 'YM_BDIR',
                                     28: '+5V', 29: 'YM_BC1', 39: None,
                                     **{37 - i: f'YM_DA{i}' for i in range(8)},
                                     **{21 - i: None for i in range(8)}, **{13 - i: None for i in range(8)}},
  FP['DIP40'])
dec()
for s in ('YM_A', 'YM_B', 'YM_C'):
    R('1k', s, 'GND')

# Mischer: TL072 an +12 V, Mittenspannung 6 V
R('10k', '+12V', 'VMID')
R('10k', 'VMID', 'GND')
CP('10u', 'VMID')
P('U24', 'Amplifier_Operational:TL072', 'TL072', {1: 'MIX_L', 2: 'SUM_L', 3: 'VMID', 7: 'MIX_R', 6: 'SUM_R',
                                                  5: 'VMID', 8: '+12V', 4: 'GND'}, FP['DIP8'])
dec('+12V')
# PWM vom Pico: RC-Tiefpass
R('1k', 'TON_PWM', 'PWM_F')
C('10n', 'PWM_F')
for side, srcs in (('L', [('SID1_OUT', '10k'), ('YM_A', '10k'), ('YM_B', '22k'), ('PWM_F', '22k'),
                          ('AUDIO_IN', '10k')]),
                   ('R', [('SID2_OUT', '10k'), ('YM_C', '10k'), ('YM_B', '22k'), ('PWM_F', '22k'),
                          ('AUDIO_IN', '10k'), ('SID1_R', '10k')])):
    for i, (src, rv) in enumerate(srcs):
        node = f'MIXIN_{side}{i}'
        CP('10u', src if src != 'SID1_R' else 'SID1_RJ', node)
        R(rv, node, f'SUM_{side}')
    R('10k', f'SUM_{side}', f'MIX_{side}')
    C('1n', f'SUM_{side}', f'MIX_{side}')
    CP('10u', f'MIX_{side}', f'AOUT_{side}')
    R('100', f'AOUT_{side}', f'CINCH_{side}')
    R('47k', f'CINCH_{side}', 'GND')
    P('J7' if side == 'L' else 'J8', 'Connector:Conn_Coaxial', f'Audio {side}', {1: f'CINCH_{side}', 2: 'GND'},
      'bitfang65:RCA_Cinch_PCB')
    # Abgriff für den Pico-ADC (Ton über HDMI): 1:3 geteilt, auf 1,65 V vorgespannt
    CP('10u', f'MIX_{side}', f'ADCAC_{side}')
    R('10k', f'ADCAC_{side}', f'ADC_{side}')
    R('10k', '+3V3', f'ADC_{side}')
    R('10k', f'ADC_{side}', 'GND')
    C('1n', f'ADC_{side}')
jumper2('JP12', 'SID1_OUT', 'SID1_RJ', 'SID1 auch rechts')

# ───────────────────────────── Bild, SD, USB-Host ─────────────────────────────
sheet('bild')
dvi = {3: 'GND', 6: 'GND', 9: 'GND', 12: '+5V', 13: None, 14: None}
for lane, (pn, pp) in (('CK', (1, 2)), ('D0', (4, 5)), ('D1', (7, 8)), ('D2', (10, 11))):
    dvi[pp] = f'DVI_{lane}P'
    dvi[pn] = f'DVI_{lane}N'
    R('0', f'HSTX_{lane}P', f'DVI_{lane}P')   # Platz für Serienwiderstand, Modul hat schon 220 Ω
    R('0', f'HSTX_{lane}N', f'DVI_{lane}N')
P('M3', 'bitfang65:DVI_Breakout', 'DVI-Breakout', dvi)

# Cinch-Bild: 4-Bit-DAC, Abschluss im Fernseher (75 Ω)
for v, rv in (('VID3', '240'), ('VID2', '470'), ('VID1', '1k'), ('VID0', '2k')):
    R(rv, v, 'CVBS')
P('J9', 'Connector:Conn_Coaxial', 'Video', {1: 'CVBS', 2: 'GND'}, 'bitfang65:RCA_Cinch_PCB')

P('M4', 'bitfang65:SD_Module', 'Micro-SD-Modul', {1: 'SD_CS', 2: 'SD_SCK', 3: 'SD_MOSI', 4: 'SD_MISO',
                                                  5: '+3V3', 6: 'GND'})
R('10k', 'SD_CS', '+3V3')
dec('+3V3')

# USB-Host (PIO-USB) für Tastatur/Maus/Hub
R('22', 'USB_DP_P', 'USB_DP')
R('22', 'USB_DM_P', 'USB_DM')
P('F', 'Device:Polyfuse', '500 mA', {1: '+5V', 2: 'USBH_5V'}, 'Fuse:Fuse_Bourns_MF-RG500')
CP('100u', 'USBH_5V')
P('J2', 'Connector:USB_A', 'USB-Host', {1: 'USBH_5V', 2: 'USB_DM', 3: 'USB_DP', 4: 'GND', 'SH': 'GND'},
  'Connector_USB:USB_A_Molex_67643_Horizontal')

# ───────────────────────────── Versorgung, Erweiterung ─────────────────────────────
sheet('strom')
P('J1', 'Connector:USB_B', 'Strom 5 V', {1: 'VBUS', 2: None, 3: None, 4: 'GND', 'SH': 'GND'},
  'Connector_USB:USB_B_OST_USB-B1HSxx_Horizontal')
P('F', 'Device:Polyfuse', '3 A', {1: 'VBUS', 2: 'VIN_F'}, 'Fuse:Fuse_Bourns_MF-RG300')
P('SW', 'Switch:SW_SPST', 'EIN/AUS', {1: 'VIN_F', 2: '+5V'}, 'Button_Switch_THT:SW_Slide_SPDT_Straight_CK_OS102011MS2Q')
CP('470u', '+5V', big=True)
R('1k', '+5V', 'LED_PWR_A')
P('D', 'Device:LED', 'POWER rot', {2: 'LED_PWR_A', 1: 'GND'}, 'LED_THT:LED_D3.0mm')

P('U29', 'Regulator_Linear:LM1117T-3.3', 'LM1117T-3.3', {3: '+5V', 2: '+3V3', 1: 'GND'},
  'Package_TO_SOT_THT:TO-220-3_Vertical')
CP('10u', '+5V')
CP('22u', '+3V3')

# MC34063 Aufwärtswandler 5 V → 15 V
P('U30', 'Regulator_Switching:MC34063AP', 'MC34063AP', {6: '+5V', 7: 'BST_IPK', 8: 'BST_DC', 1: 'BST_SW',
                                                       2: 'GND', 3: 'BST_CT', 4: 'GND', 5: 'BST_FB'}, FP['DIP8'])
R('0R33', '+5V', 'BST_IPK')
R('180', 'BST_IPK', 'BST_DC')
P('L', 'Device:L', '220u', {1: 'BST_IPK', 2: 'BST_SW'}, 'Inductor_THT:L_Radial_D10.0mm_P5.00mm_Fastron_07P')
P('D', 'Device:D_Schottky', '1N5819', {2: 'BST_SW', 1: '+15V'}, 'Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal')
C('1n', 'BST_CT')
R('24k', '+15V', 'BST_FB')
R('2k2', 'BST_FB', 'GND')
CP('100u', '+15V')
CP('100u', '+5V')
P('U31', 'Regulator_Linear:L7812', 'L7812CV', {1: '+15V', 2: 'GND', 3: '+12V'},
  'Package_TO_SOT_THT:TO-220-3_Vertical')
C('330n', '+15V')
CP('10u', '+12V')
P('U32', 'Regulator_Linear:L78L09_TO92', '78L09', {3: '+12V', 2: 'GND', 1: '+9V'},
  'Package_TO_SOT_THT:TO-92_Inline')
C('330n', '+12V')
CP('10u', '+9V')

for net in ('+5V', '+15V', 'SID1_VDD', 'SID2_VDD', 'USBH_5V'):
    P('#FLG', 'power:PWR_FLAG', 'PWR_FLAG', {1: net})

# Erweiterungsport 2×25
exp = ['+5V', 'GND'] + [x for pair in zip(A[:8], A[8:]) for x in pair] + ['GND', 'GND'] + D \
    + ['R/W', 'PHI2B', 'PHI0', 'SYNC', '/RESET', '/IRQ', '/NMI', 'RDY', '/INH',
       '/EXP0', '/EXP1', '/EXP2', '/EXP3', 'AUDIO_IN', '+3V3', '+12V', 'GND', 'GND', '+5V', 'GND', None, None]
assert len(exp) == 50, len(exp)
P('J12', 'Connector_Generic:Conn_02x25_Odd_Even', 'Erweiterungsport', {i + 1: n for i, n in enumerate(exp)},
  'Connector_PinHeader_2.54mm:PinHeader_2x25_P2.54mm_Vertical')
R('100k', 'AUDIO_IN', 'GND')
