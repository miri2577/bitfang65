; Bitfang 65 – BIOS des eigenen Modus: Ein-/Ausgabe über den Pico ($C000–$C00F,
; docs/pico-schnittstelle.md), Zeileneingabe, Reset und Vektoren.
; Lizenz: MIT (siehe LICENSE-SOFTWARE).

        .setcpu "6502"
        .import INIT, MIRQ
        .importzp TRMPOS
        .export BFOUT, BFGET, BFIN, BFINLN

KBD     = $C000         ; nächstes Zeichen, 0 = keins
KSTAT   = $C001         ; Bit 7 = Zeichen da, Bit 6 = STOP
CHROUT  = $C002
STATUS  = $C003
P0      = $C004
CMD     = $C00C
DATA    = $C00D
CURX    = $C00E

BUF     = $0200         ; Eingabepuffer des BASIC (BUFPAG = 2)
BUFLEN  = 240

        .segment "BIOS"

; Zeichen ausgeben. A bleibt erhalten (BASIC verlässt sich darauf).
; LF (10) wird verschluckt, weil CR auf dem Bildschirm schon eine neue Zeile beginnt.
BFOUT:  cmp #10
        beq @aus
        sta CHROUT
@aus:   rts

; Taste holen ohne Warten (GET): A = Zeichen oder 0, Z gesetzt wenn keins
BFGET:  lda KBD
        rts

; Auf eine Taste warten
BFIN:   lda KSTAT
        bpl BFIN
        lda KBD
        beq BFIN
        rts

; Zeile eingeben über den Bildschirmeditor des Pico (Befehl INPUT $09): Cursortasten,
; Überschreiben, Einfügen/Löschen; RETURN liefert die logische Zeile unter dem Cursor in DATA.
; Ende: BUF ist mit 0 abgeschlossen, A = 0, X/Y zeigen auf BUF-1.
BFINLN: lda #0                  ; ab Startspalte (ohne Fragetext)
        sta P0
        lda #$09
        sta CMD
@warte: lda STATUS
        bmi @warte
        ldx #0
@hole:  lda DATA
        sta BUF,x
        beq @fertig
        inx
        cpx #BUFLEN-1
        bcc @hole
        lda #0
        sta BUF,x
@fertig:
        sta TRMPOS              ; Cursor steht am Zeilenanfang
        ldx #<(BUF-1)
        ldy #>(BUF-1)
        lda #0
        rts

; ---------------------------------------------------------------- Start
RESET:  sei
        cld
        ldx #$FF
        txs
        lda #0
        sta $C0D0               ; Flashfenster aus, RAM-Bank 0
        sta $C0D8               ; Flash schreibgeschützt
        lda #1                  ; CLS
        sta CMD
        jmp INIT

NMI:    rti

        .segment "VECTORS"
        .word NMI, RESET, MIRQ
