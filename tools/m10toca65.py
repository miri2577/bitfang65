"""Übersetzt Microsofts BASIC M6502 (MACRO-10-Quelltext, github.com/microsoft/BASIC-M6502, MIT)
in ca65-Quelltext für den Bitfang 65.

Der Übersetzer
  - wertet Schalter, IFE/IFN/IF1/IF2/IFDEF/IFNDEF/IFDIF/IFIDN, DEFINE-Makros, IRPC und REPEAT selbst aus,
  - rechnet Zahlen in der jeweiligen RADIX und ^O/^D/^B um,
  - setzt die M6502-Opcodes um (LDAI → LDA #, LDADY → LDA (zp),Y, JMPD → JMP (abs), ",X," → a:abs,X),
  - setzt die Datenbefehle um (ADR, DC, DT, DCI, DCE, EXP, XWD, BLOCK, nackte Zahlen),
  - wendet die Patchliste an (unsere Ein-/Ausgabe, Schalter, Banner), siehe PATCHES.

Aufruf: python -I tools/m10toca65.py m6502.asm basic/msbasic.s
"""
import re
import sys

# ------------------------------------------------------------------ Patchliste
# (alter Text, neuer Text) – jeder alte Text muss genau einmal vorkommen.
# Eigene Befehle (basic/ext.s): Schlüsselwort → Routine
EXT_WORDS = ["CLS", "COLOR", "LOCATE", "MODE", "PLOT", "LINE", "BOX", "CIRCLE", "SOUND", "PLAY", "QUIET",
             "LOAD", "SAVE", "DIR", "KILL", "MON", "SYS"]
EXT_HANDLER = ["XCLS", "XCOLOR", "XLOCAT", "XMODE", "XPLOT", "XLINE", "XBOX", "XCIRCL", "XSOUND", "XPLAY",
               "XQUIET", "XLOAD", "XSAVE", "XDIR", "XKILL", "XMON", "XSYS"]

PATCHES = [
    # Schalter: eigener Rechner "STM" (REALIO=5) als Grundlage, ROM ab $D000, Programmtext ab $0300
    ("REALIO=4\t\t\t;5=STM", "REALIO=5\t\t\t;5=STM (BITFANG 65)"),
    ("LINLEN==72\t\t\t;TERMINAL LINE LENGTH.", "LINLEN==40\t\t\t;TERMINAL LINE LENGTH."),
    ("ROMLOC= ^O20000\t\t\t;ADDRESS OF START OF PURE SEGMENT.",
     "ROMLOC= ^O150000\t\t\t;ADDRESS OF START OF PURE SEGMENT. ($D000)"),
    ("RAMLOC= ^O40000\t\t\t;USED ONLY IF ROMSW=1", "RAMLOC= ^O1400\t\t\t;USED ONLY IF ROMSW=1 ($0300)"),
    ("IFE\tREALIO-4,<\n\tRORSW==1\n\tNULCMD==0",
     "IFE\tREALIO-5,<\n\tBUFPAG==2\n\tBUF=BUFPAG*256\n\tBUFLEN==240\n\tSTKEND=507\n"
     "\tNULCMD==0\n\tGETCMD==1\n\tCLMWID==10\n\tLNGERR==1\n\tRESPTR=^O360\n\tOUTCH=BFOUT\n\tCZGETL=BFGET>\n"
     "IFE\tREALIO-4,<\n\tRORSW==1\n\tNULCMD==0"),
    # Kein Fragen nach Speichergröße und Zeilenbreite: Programmtext $0300, Speicherende $C000 (48 KB)
    ("\tLDWDI\tMEMORY\n", "IFE\tREALIO-5,<\n\tLDWDI\tRAMLOC\n\tSTWD\tTXTTAB\n\tLDWDI\t^O140000\n"
     "\tSTWD\tMEMSIZ\n\tSTWD\tFRETOP\n\tJMP\tASKAGN>\n\tLDWDI\tMEMORY\n"),
    # Die Abfrage wird übersprungen; das "A"-Osterei (Autorenzeile) entfällt, sonst reicht BEQ nicht
    ('IFE\tKIMROM,<\n\tCMPI\t"A"\t\t;IS IT AN "A"?\n\tBEQ\tTYPAUT>',
     'IFE\tKIMROM,<\nIFN\tREALIO-5,<\n\tCMPI\t"A"\t\t;IS IT AN "A"?\n\tBEQ\tTYPAUT>>'),
    # Zeileneingabe: Bildschirm-Zeileneditor des BIOS (füllt BUF, A=0, X/Y = BUF-1)
    ("INLIN:\tLDXI\t0\nINLINC:", "INLIN:\nIFE\tREALIO-5,<\n\tJMP\tBFINLN>\n\tLDXI\t0\nINLINC:"),
    # Einzelzeichen holen (INCHR), wird u. a. von INLIN der anderen Rechner benutzt
    ("INCHR:\t\nIFE\tREALIO-3,<", "INCHR:\t\nIFE\tREALIO-5,<\n\tJSR\tBFIN>\nIFE\tREALIO-3,<"),
    # STOP-Taste: Strg+C / Pause setzt KSTAT Bit 6 ($C001)
    ("STOP:\tBCS\tSTOPC", "IFE\tREALIO-5,<\nISCNTC: LDA\t^O140001\n\tANDI\t^O100\n\tBEQ\tISCRTS\n"
     "\tLDAI\t3\n\tCMPI\t3>\nSTOP:\tBCS\tSTOPC"),
    # DT (Text als Bytes) enthält ein einzelnes '"' – der Übersetzer setzt DT selbst um
    ('DEFINE\tDT(Q),<\nIRPC\tQ,<IFDIF <Q><">,<EXP "Q">>>', "DEFINE\tDT(Q),<IRPC>"),
    # Fehlerkürzel ohne Bit 7 im letzten Zeichen (früher von 7-Bit-Terminals ignoriert, bei uns Latin-1)
    ("DEFINE\tDCE(X),<Q=Q+2\n\tDC(X)>", "DEFINE\tDCE(X),<Q=Q+2\n\tDT(X)>"),
    # Eigene Befehle (basic/ext.s) vor NEW einreihen, damit SCRATK (NEW) der letzte Befehl bleibt
    ("\tADR(SCRATH-1)\n",
     "IFE\tREALIO-5,<\n" + "".join("\tADR(%s-1)\n" % h for h in EXT_HANDLER) + ">\n\tADR(SCRATH-1)\n"),
    ('\tDCI"NEW"\n',
     "IFE\tREALIO-5,<\n" + "".join('\tDCI"%s"\n' % k for k in EXT_WORDS) + '>\n\tDCI"NEW"\n'),
    # Schlüsselworttabelle > 256 Bytes: CRUNCH und LIST lesen sie über den Zeiger RESPTR ($F0)
    ('MUSTCR: STY\tBUFPTR\t\t;SAVE BUFFER POINTER.\n\tLDYI\t0\t\t;LOAD RESLST POINTER.\n\tSTY\tCOUNT\t\t;ALSO CLEAR COUNT.\n\tDEY\n\tSTX\tTXTPTR\t\t;SAVE TEXT POINTER FOR LATER USE.\n\tDEX\nRESER:\tINY\nRESPUL: INX\nRESCON: LDA\tBUFOFS,X\n\tSEC\t\t\t;PREPARE TO SUBSTARCT.\n\tSBC\tRESLST,Y\t;CHARACTERS EQUAL?\n\tBEQ\tRESER\t\t;YES, CONTINUE SEARCH.\n\tCMPI\t128\t\t;NO BUT MAYBE THE END IS HERE.\n\tBNE\tNTHIS\t\t;NO, TRULY UNEQUAL.\n\tORA\tCOUNT\n',
     'MUSTCR: STY\tBUFPTR\n\tLDAI\tRESLST&255\n\tSTA\tRESPTR\n\tLDAI\tRESLST/256\n\tSTA\tRESPTR+1\n\tLDYI\t0\n\tSTY\tCOUNT\n\tSTX\tTXTPTR\n\tDEX\n\tJMP\tRESPUL\nRESER:\tINC\tRESPTR\n\tBNE\tRESPUL\n\tINC\tRESPTR+1\nRESPUL: INX\nRESCON: LDA\tBUFOFS,X\n\tLDYI\t0\n\tSEC\n\tSBCDY\tRESPTR\n\tBEQ\tRESER\n\tCMPI\t128\n\tBNE\tNTHIS\n\tORA\tCOUNT\n'),
    ('NTHIS:\tLDX\tTXTPTR\t\t;RESTORE TEXT POINTER.\n\tINC\tCOUNT\t\t;INCREMENT RES WORD COUNT.\nNTHIS1: INY\n\tLDA\tRESLST-1,Y,\t;GET RES CHARACTER.\n\tBPL\tNTHIS1\t\t;END OF ENTRY?\n\tLDA\tRESLST,Y,\t;YES. IS IT THE END?\n\tBNE\tRESCON\t\t;NO, TRY THE NEXT WORD.\n',
     'NTHIS:\tLDX\tTXTPTR\n\tINC\tCOUNT\nNTHIS1: LDYI\t0\n\tLDADY\tRESPTR\n\tINC\tRESPTR\n\tBNE\tNTHIS2\n\tINC\tRESPTR+1\nNTHIS2: TAY\n\tBPL\tNTHIS1\n\tLDYI\t0\n\tLDADY\tRESPTR\n\tBNE\tRESCON\n'),
    ("\tLDYI\t255\t\t;LOOK AT RES'D WORD LIST.\nRESRCH: DEX\t\t\t;IS THIS THE RES'D WORD?\n\tBEQ\tPRIT3\t\t;YES, GO TOSS IT UP..\nRESCR1: INY\n\tLDA\tRESLST,Y,\t;END OF ENTRY?\n\tBPL\tRESCR1\t\t;NO, CONTINUE PASSING.\n\tBMI\tRESRCH\nPRIT3:\tINY\n\tLDA\tRESLST,Y\n\tBMI\tPRIT4\t\t;END OF RESERVED WORD.\n\tJSR\tOUTDO\t\t;PRINT IT.\n\tBNE\tPRIT3\t\t;END OF ENTRY? NO, TYPE REST.\n",
     '\tLDAI\t<RESLST-1>&255\n\tSTA\tRESPTR\n\tLDAI\t<RESLST-1>/256\n\tSTA\tRESPTR+1\n\tLDYI\t0\nRESRCH: DEX\n\tBEQ\tPRIT3\nRESCR1: INC\tRESPTR\n\tBNE\tRESCR2\n\tINC\tRESPTR+1\nRESCR2: LDADY\tRESPTR\n\tBPL\tRESCR1\n\tBMI\tRESRCH\nPRIT3:\tINC\tRESPTR\n\tBNE\tPRIT5\n\tINC\tRESPTR+1\nPRIT5:\tLDADY\tRESPTR\n\tBMI\tPRIT4\n\tJSR\tOUTDO\n\tBNE\tPRIT3\n'),
    # Banner
    ('IFE\tREALIO-5,<DT"STM BASIC V1.1">', 'IFE\tREALIO-5,<DT"BITFANG 65 BASIC V1.1">'),
    # RAM-Version: Platz für den Hilfsstapel im ROM nicht nötig
    ("LASTWR::\n\tBLOCK\t100\t\t;SPACE FOR TEMP STACK.", "LASTWR::"),
]

# Vom BIOS benutzte BASIC-Symbole
EXPORTS = ["INIT", "READY", "START", "TRMPOS", "TXTTAB", "VARTAB", "MEMSIZ", "FRETOP", "LINNUM",
           "CHRGET", "CHRGOT", "TXTPTR", "FRMNUM", "GETADR", "GETBYT", "COMBYT", "CHKCOM", "SNERR",
           "FCERR", "LINPRT", "STROUT", "OUTDO", "CRDO", "FRMEVL", "CURLIN", "BUF", "INLIN",
           "STMDSP", "RESLST", "NEWSTT", "GONE", "CHANNL", "CNTWFL", "SCRTCH", "STXTPT", "LINKPRG",
           "FLOATC", "GIVAYF", "AYINT", "FACEXP", "FACHO", "FACLO", "FACMO", "FACSGN", "MAKINT",
           "ISCNTC", "LINGET", "FNDLIN", "LOWTR", "STREND", "ARYTAB", "PRTFLG", "INPFLG", "VALTYP",
           "INTFLG", "DSCTMP", "FRESTR", "STRINI", "PUTNEW", "STRSPA", "FRETMS", "FREFAC", "QINT",
           "MOVFM", "MOVMF", "FOUT", "FIN", "CONINT", "GTBYTC", "CHKCLS", "CHKOPN", "SYNCHR",
           "POKER", "LNKPRG", "RUNC", "TYPERR", "OUTQST", "OMERR", "STKINI"]
IMPORTS = ["BFOUT", "BFGET", "BFIN", "BFINLN"] + EXT_HANDLER

MNEM = set("""ADC AND ASL BCC BCS BEQ BIT BMI BNE BPL BRK BVC BVS CLC CLD CLI CLV CMP CPX CPY DEC DEX DEY
EOR INC INX INY JMP JSR LDA LDX LDY LSR NOP ORA PHA PHP PLA PLP ROL ROR RTI RTS SBC SEC SED SEI STA STX
STY TAX TAY TSX TXA TXS TYA""".split())
IMM = {m + "I": m for m in ["LDA", "LDX", "LDY", "CMP", "CPX", "CPY", "ADC", "SBC", "AND", "ORA", "EOR"]}
INDY = {m + "DY": m for m in ["LDA", "STA", "CMP", "ADC", "SBC", "AND", "ORA", "EOR"]}
INDX = {m + "DX": m for m in ["LDA", "STA", "CMP", "ADC", "SBC", "AND", "ORA", "EOR"]}
RESERVED = MNEM | {"A", "X", "Y", "S", "P"}
IGNORE = {"TITLE", "SEARCH", "SALL", "PAGE", "SUBTTL", "XLIST", "LIST", ".XCREF", ".CREF", "PRINTX",
          "PURGE", "RADIX", "END", "LALL", "XALL", ".SALL"}


class Err(Exception):
    pass


class Conv:
    def __init__(self):
        self.sym = {}          # vom Übersetzer bekannte Zahlenwerte
        self.assigned = {}     # Anzahl Zuweisungen je Symbol
        self.macros = {}
        self.radix = 10
        self.out = []
        self.uniq = 0
        self.seg = None
        self.romloc = None
        self.labels = set()

    # -------------------------------------------------------------- Namen
    def name(self, n):
        n = n.upper()
        n = n.replace("$", "S_").replace("%", "P_").replace(".", "D_")
        if n in RESERVED:
            n = n + "_"
        return n

    # -------------------------------------------------------------- Ausdrücke
    def tokens(self, e):
        toks = []
        i = 0
        while i < len(e):
            ch = e[i]
            if ch in " \t":
                i += 1
            elif ch == '"':
                j = e.index('"', i + 1)
                s = e[i + 1:j]
                if len(s) != 1:
                    raise Err(f"Zeichenkonstante {e[i:j+1]!r}")
                toks.append(("num", ord(s)))
                i = j + 1
            elif ch == "^":
                m = re.match(r"\^([ODB])([0-9]+)", e[i:], re.I)
                if not m:
                    raise Err(f"unbekanntes ^ in {e!r}")
                base = {"O": 8, "D": 10, "B": 2}[m.group(1).upper()]
                toks.append(("num", int(m.group(2), base)))
                i += m.end()
            elif ch.isdigit():
                m = re.match(r"[0-9]+\.?", e[i:])
                t = m.group(0)
                toks.append(("num", int(t[:-1], 10) if t.endswith(".") else self.radnum(t)))
                i += m.end()
            elif ch.isalpha() or ch in "$%._":
                m = re.match(r"[A-Za-z0-9$%._]+", e[i:])
                t = m.group(0)
                if t == ".":
                    toks.append(("pc", "*"))
                else:
                    toks.append(("sym", t.upper()[:6]))
                i += m.end()
            elif ch in "+-*/&!<>()":
                toks.append(("op", ch))
                i += 1
            else:
                raise Err(f"Zeichen {ch!r} in Ausdruck {e!r}")
        return toks

    def radnum(self, t):
        # MACRO-10 nimmt Ziffern 8/9 auch in RADIX 8 hin (Stellenwert × Basis)
        v = 0
        for ch in t:
            v = v * self.radix + int(ch)
        return v

    def value(self, e):
        """Zahlenwert, wenn alle Symbole bekannt sind, sonst None."""
        try:
            toks = self.tokens(e)
        except Err:
            return None
        py = []
        for k, v in toks:
            if k == "num":
                py.append(str(v))
            elif k == "sym":
                if v not in self.sym:
                    return None
                py.append(str(self.sym[v]))
            elif k == "pc":
                return None
            else:
                py.append({"<": "(", ">": ")", "!": "|", "/": "//"}.get(v, v))
        try:
            return int(eval(" ".join(py), {"__builtins__": {}}))
        except Exception:
            return None

    def expr(self, e):
        """ca65-Ausdruck."""
        out = []
        for k, v in self.tokens(e):
            if k == "num":
                out.append(f"${v:X}" if v > 9 else str(v))
            elif k == "sym":
                if v in self.sym and self.assigned.get(v, 0) > 1:
                    out.append(str(self.sym[v]))      # Zähler wie Q: aktueller Wert
                else:
                    out.append(self.name(v))
            elif k == "pc":
                out.append("*")
            else:
                out.append({"<": "(", ">": ")", "!": "|"}.get(v, v))
        return "".join(out)

    # -------------------------------------------------------------- Eingabe zerlegen
    @staticmethod
    def strip_comment(line):
        q = False
        for i, ch in enumerate(line):
            if ch == '"':
                q = not q
            elif ch == ";" and not q:
                return line[:i]
        return line

    @staticmethod
    def balance(text):
        d = 0
        q = False
        for ch in text:
            if ch == '"':
                q = not q
            elif not q:
                if ch == "<":
                    d += 1
                elif ch == ">":
                    d -= 1
        return d

    @staticmethod
    def take_bracket(s, start):
        """s[start] == '<' → (Inhalt, Index nach '>')."""
        d = 0
        q = False
        for i in range(start, len(s)):
            ch = s[i]
            if ch == '"':
                q = not q
            elif not q:
                if ch == "<":
                    d += 1
                elif ch == ">":
                    d -= 1
                    if d == 0:
                        return s[start + 1:i], i + 1
        raise Err("Klammer offen: " + s[start:start + 60])

    # -------------------------------------------------------------- Hauptschleife
    def run(self, text):
        for a, b in PATCHES:
            n = text.count(a)
            if n != 1:
                raise Err(f"Patch passt {n}-mal: {a[:50]!r}")
            text = text.replace(a, b)
        # COMMENT x ... x entfernen
        text = re.sub(r"(?m)^COMMENT\s*(\S)(.*?)\1", "", text, flags=re.S)
        lines = text.replace("\f", "\n").split("\n")
        lines = [self.strip_comment(l).rstrip() for l in lines]
        self.process(lines)

    def process(self, lines):
        i = 0
        while i < len(lines):
            line = lines[i]
            i += 1
            while self.balance(line) > 0 and i < len(lines):
                line = line + "\n" + lines[i]
                i += 1
            if line.strip():
                self.statement(line)

    def emit(self, s):
        self.out.append(s)

    def statement(self, line):
        s = line.strip()
        # Labels
        while True:
            m = re.match(r"^([A-Za-z0-9$%._]+)\s*(::?!?)\s*", s)
            if not m or "=" in s[:m.end()]:
                break
            lab = m.group(1).upper()[:6]
            self.label(lab)
            s = s[m.end():]
        if not s:
            return
        # Zuweisung
        m = re.match(r"^([A-Za-z0-9$%._]+)\s*(==?|=:)\s*(.+)$", s, re.S)
        if m and not re.match(r"^[A-Z]+\s", s.upper()[:len(m.group(1)) + 1]):
            self.assign(m.group(1).upper()[:6], m.group(3).strip())
            return
        m = re.match(r"^([A-Za-z.][A-Za-z0-9.]*)\s*(.*)$", s, re.S)
        op = m.group(1).upper() if m else ""
        rest = m.group(2).strip() if m else s
        if op in ("IFE", "IFN", "IFG", "IFL", "IFGE", "IFLE"):
            cond, body = self.split_cond(rest)
            v = self.value(cond)
            if v is None:
                raise Err(f"Bedingung nicht auswertbar: {op} {cond}")
            ok = {"IFE": v == 0, "IFN": v != 0, "IFG": v > 0, "IFL": v < 0, "IFGE": v >= 0, "IFLE": v <= 0}[op]
            if ok:
                self.process(body.split("\n"))
            return
        if op in ("IF1", "IF2"):
            _, body = self.split_cond(rest, nocond=True)
            if op == "IF2":
                self.process(body.split("\n"))
            return
        if op in ("IFDEF", "IFNDEF"):
            cond, body = self.split_cond(rest)
            known = cond.strip().upper()[:6] in self.sym or cond.strip().upper()[:6] in self.labels
            if known == (op == "IFDEF"):
                self.process(body.split("\n"))
            return
        if op in ("IFDIF", "IFIDN"):
            a, j = self.take_bracket(rest, rest.index("<"))
            b, j2 = self.take_bracket(rest, rest.index("<", j))
            body, _ = self.take_bracket(rest, rest.index("<", j2))
            if (a.strip() != b.strip()) == (op == "IFDIF"):
                self.process(body.split("\n"))
            return
        if op == "DEFINE":
            self.define(rest)
            return
        if op == "REPEAT":
            cnt, body = self.split_cond(rest)
            for _ in range(self.value(cnt)):
                self.process(body.split("\n"))
            return
        if op == "IRPC":
            var, body = rest.split(",", 1)
            inner, _ = self.take_bracket(body.strip(), 0)
            # Zeichen kommen aus dem umgebenden Makroargument (bereits eingesetzt)
            raise Err("IRPC außerhalb eines Makros")
        if op == "RADIX":
            self.radix = int(rest.split()[0], 10)
            return
        if op == "ORG":
            v = self.value(rest)
            self.org(v)
            return
        if op in IGNORE or op.startswith("."):
            return
        if op in self.macros:
            self.expand(op, rest)
            return
        self.instruction(op, rest, s)

    def split_cond(self, rest, nocond=False):
        if nocond:
            k = rest.index("<")
            body, _ = self.take_bracket(rest, k)
            return "", body
        cond, tail = rest.split(",", 1)
        tail = tail.strip()
        body, _ = self.take_bracket(tail, tail.index("<"))
        return cond.strip(), body

    # -------------------------------------------------------------- Makros
    def define(self, rest):
        m = re.match(r"^([A-Za-z0-9.]+)\s*(\(([^)]*)\))?\s*,?\s*", rest, re.S)
        name = m.group(1).upper()
        args = [a.strip().upper() for a in m.group(3).split(",")] if m.group(3) else []
        tail = rest[m.end():]
        body, _ = self.take_bracket(tail, tail.index("<"))
        self.macros[name] = (args, body)

    def expand(self, name, rest):
        args, body = self.macros[name]
        vals = []
        r = rest.strip()
        if r.startswith("("):
            d = 0
            for j, ch in enumerate(r):
                d += ch == "("
                d -= ch == ")"
                if d == 0:
                    vals = [r[1:j]]
                    break
        elif r.startswith('"'):
            vals = [r]
        elif r:
            vals = [x.strip() for x in r.split(",")] if len(args) > 1 else [r]
        self.uniq += 1
        text = body
        # IRPC Q,<IFDIF <Q><">,<EXP "Q">> – einzige Verwendung: DT"TEXT"
        if "IRPC" in text:
            s = vals[0].strip().strip('"') if vals else ""
            for ch in s:
                self.emit(f"\t.byte\t${ord(ch):02X}\t; '{ch}'")
            return
        for a, v in zip(args, vals):
            text = re.sub(rf"(?<![A-Za-z0-9$%.]){re.escape(a)}(?![A-Za-z0-9$%.])", lambda _m: v, text)
        text = text.replace("%Q", f"LQ{self.uniq}")
        self.process(text.split("\n"))

    # -------------------------------------------------------------- Symbole
    def label(self, lab):
        self.labels.add(lab)
        self.emit(f"{self.name(lab)}:")

    def assign(self, sym, e):
        self.assigned[sym] = self.assigned.get(sym, 0) + 1
        v = self.value(e)
        if v is not None:
            self.sym[sym] = v
        if self.assigned[sym] == 1:
            self.pending_assign = getattr(self, "pending_assign", [])
            self.emit(f"{self.name(sym)}\t= {self.expr(e) if v is None else self.num(v)}")
        else:
            self.emit(f"; {sym} := {e}")

    @staticmethod
    def num(v):
        return f"${v:X}" if v > 9 else str(v)

    def org(self, v):
        if v is None:
            raise Err("ORG ohne Wert")
        seg = "ROM" if self.romloc is not None and v == self.romloc else ("ZP" if v < 255 else "P1")
        if seg != self.seg:
            self.emit(f'\n.segment "BASIC_{seg}"')
            self.seg = seg
        self.emit(f"\t.org\t{self.num(v)}")

    # -------------------------------------------------------------- Befehle und Daten
    def instruction(self, op, rest, whole):
        if op in MNEM or op in IMM or op in INDY or op in INDX or op == "JMPD":
            self.cpu(op, rest)
            return
        if op == "ADR":
            arg = rest.strip()
            if arg.startswith("(") and arg.endswith(")"):
                arg = arg[1:-1]
            self.emit(f"\t.word\t{self.expr(arg)}")
            return
        if op == "DC":
            s = rest.strip()
            if s.startswith("(") and s.endswith(")"):
                s = s[1:-1].strip()
            if not (s.startswith('"') and s.endswith('"')):
                raise Err("DC " + s)
            s = s[1:-1]
            b = [ord(c) for c in s]
            b[-1] |= 0x80
            self.emit("\t.byte\t" + ",".join(f"${x:02X}" for x in b) + f"\t; {s}")
            return
        if op == "BLOCK":
            self.emit(f"\t.res\t{self.expr(rest)}")
            return
        if op == "EXP":
            for part in rest.split(","):
                self.emit(f"\t.byte\t{self.expr(part)}")
            return
        if op == "XWD":
            l, r = rest.split(",")
            if self.value(l) != 0o1000:
                raise Err("XWD " + rest)
            self.emit(f"\t.byte\t{self.expr(r)}")
            return
        # nackter Ausdruck = ein Byte
        try:
            self.emit(f"\t.byte\t{self.expr(whole)}")
        except Err as e:
            raise Err(f"unbekannt: {whole!r} ({e})")

    def operand(self, r):
        """ca65 hält "(…)" am Anfang eines Operanden für indirekt – dann 0+ davor."""
        e = self.expr(r)
        return "0+" + e if e.startswith("(") else e

    def cpu(self, op, rest):
        r = rest.strip()
        if op in IMM:
            # MACRO-10 schneidet Direktwerte still auf ein Byte ab, ca65 nicht
            v = self.value(r)
            if v is not None:
                self.emit(f"\t{IMM[op]}\t#{self.num(v & 255)}")
            else:
                e = self.expr(r)
                self.emit(f"\t{IMM[op]}\t#{e if re.fullmatch(r'[A-Z0-9_$]+', e) else '<(' + e + ')'}")
            return
        if op in INDY:
            self.emit(f"\t{INDY[op]}\t({self.expr(r)}),Y")
            return
        if op in INDX:
            self.emit(f"\t{INDX[op]}\t({self.expr(r)},X)")
            return
        if op == "JMPD":
            self.emit(f"\tJMP\t({self.expr(r)})")
            return
        if not r:
            self.emit(f"\t{op}")
            return
        if r.upper() in ("A", "A,"):
            self.emit(f"\t{op}\tA")
            return
        force = r.endswith(",")
        if force:
            r = r[:-1].rstrip()
        m = re.match(r"^(.*),\s*([XY])$", r, re.S | re.I)
        if m:
            pre = ""  # ",X," ist nur Schreibweise, keine erzwungene Adresslänge
            self.emit(f"\t{op}\t{pre}{self.operand(m.group(1))},{m.group(2).upper()}")
        else:
            self.emit(f"\t{op}\t{self.operand(r)}")


def main():
    src, dst = sys.argv[1], sys.argv[2]
    text = open(src, encoding="latin-1").read().replace("\r\n", "\n")
    c = Conv()
    c.romloc = 0o150000
    c.run(text)
    head = [
        "; Microsoft BASIC M6502 V1.1 für den Bitfang 65",
        "; Erzeugt mit tools/m10toca65.py aus github.com/microsoft/BASIC-M6502 (m6502.asm).",
        "; Copyright (c) Microsoft Corporation, MIT-Lizenz (siehe basic/LICENSE-MICROSOFT).",
        "; Nicht von Hand ändern – Änderungen gehören in die Patchliste des Übersetzers.",
        "",
        "\t.setcpu\t\"6502\"",
        "\t.feature\tlabels_without_colons",
        "\t.import\t" + ", ".join(IMPORTS),
        "\t.export\t" + ", ".join(c.name(e) for e in EXPORTS if e in c.labels or e in c.assigned),
        "",
    ]
    open(dst, "w", encoding="utf-8", newline="\n").write("\n".join(head + c.out) + "\n")
    print(f"{len(c.out)} Zeilen, {len(c.labels)} Labels, {len(c.macros)} Makros")


if __name__ == "__main__":
    try:
        main()
    except Err as e:
        print("FEHLER:", e)
        sys.exit(1)
