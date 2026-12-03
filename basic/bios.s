; Bitfang 65 – BIOS des eigenen Modus: Ein-/Ausgabe über den Pico ($C000–$C00F,
; docs/pico-schnittstelle.md), Zeileneingabe, Reset und Vektoren.
; Lizenz: MIT (siehe LICENSE-SOFTWARE).

        .setcpu "6502"
        .import INIT
        .importzp TRMPOS
        .export BFOUT, BFGET, BFIN, BFINLN

KBD     = $C000         ; nächstes Zeichen, 0 = keins
KSTAT   = $C001         ; Bit 7 = Zeichen da, Bit 6 = STOP
CHROUT  = $C002
STATUS  = $C003
CMD     = $C00C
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

; Zeile eingeben: Zeichen nach BUF, Echo auf den Bildschirm, Rückschritt löscht.
; Ende mit RETURN: BUF ist mit 0 abgeschlossen, A = 0, X/Y zeigen auf BUF-1.
BFINLN: ldx #0
@taste: jsr BFIN
        cmp #13
        beq @fertig
        cmp #8
        beq @rueck
        cmp #32
        bcc @taste              ; andere Steuerzeichen (Cursor) vorerst ignorieren
        cpx #BUFLEN-1
        bcs @taste              ; Puffer voll
        sta BUF,x
        sta CHROUT
        inx
        bne @taste
@rueck: cpx #0
        beq @taste
        dex
        lda #8
        sta CHROUT
        jmp @taste
@fertig:
        lda #0
        sta BUF,x
        sta TRMPOS              ; Echo ging nicht über BASIC: Spalte zurücksetzen
        lda #13
        sta CHROUT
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
IRQ:    rti

        .segment "VECTORS"
        .word NMI, RESET, IRQ
