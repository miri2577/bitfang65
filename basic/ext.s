; Bitfang 65 – BASIC-Erweiterungen des eigenen Modus. Jeder Befehl wertet nur seine Parameter
; aus und reicht sie als Pico-Befehl weiter (docs/pico-schnittstelle.md); die Arbeit macht der Pico.
;
;   CLS                         COLOR f[,h[,r]]          LOCATE spalte,zeile     MODE n
;   PLOT x,y[,f]                LINE x1,y1,x2,y2[,f]     BOX x1,y1,x2,y2[,f[,voll]]
;   CIRCLE x,y,r[,f]            SOUND stimme,hz,dauer[,lautst]   PLAY "mml"    QUIET
;   LOAD "name"                 SAVE "name"              DIR ["muster"]         KILL "name"
;
; Aufruf durch BASIC (Sprungtabelle STMDSP): A = Zeichen nach dem Befehlswort, TXTPTR zeigt darauf.
; Lizenz: MIT (siehe LICENSE-SOFTWARE).

        .setcpu "6502"
        .importzp TRMPOS, TXTTAB, VARTAB, POKER, CHRGET, CHRGOT
        .import FRMNUM, FRMEVL, FRESTR, GETADR, GETBYT, CHKCOM, COMBYT
        .import OUTDO, CRDO, OUTQST, TYPERR, OMERR, LNKPRG, RUNC, READY
        .export XCLS, XCOLOR, XLOCAT, XMODE, XPLOT, XLINE, XBOX, XCIRCL
        .export XSOUND, XPLAY, XQUIET, XLOAD, XSAVE, XDIR, XKILL, PCMD

STATUS  = $C003
P0      = $C004
P1      = $C005
P2      = $C006
P3      = $C007
P4      = $C008
P5      = $C009
P6      = $C00A
P7      = $C00B
CMD     = $C00C
DATA    = $C00D
CURX    = $C00E
CURY    = $C00F

        .segment "BIOS"

; ---------------------------------------------------------------- Hilfen
; Pico-Befehl A ausführen und warten, bis er fertig ist
PCMD:   sta CMD
@w:     lda STATUS
        bmi @w
        rts

; 16-Bit-Zahl 0–65535 auswerten: X = lo, A = hi
GETW:   jsr FRMNUM
        jsr GETADR
        ldx POKER
        lda POKER+1
        rts

; Folgt ein Komma? Dann überspringen, C = 1; sonst C = 0
OPTCOM: jsr CHRGOT
        cmp #','
        bne @nein
        jsr CHRGET
        sec
        rts
@nein:  clc
        rts

; Optionaler Byte-Parameter nach Komma → Pico-Register X (Offset ab P0), sonst Vorgabe A
OPTBYT: sta P0,x
        txa
        pha
        jsr OPTCOM
        bcc @nein
        jsr GETBYT
        pla
        tay
        txa
        sta P0,y
        sec
        rts
@nein:  pla
        clc
        rts

; x,y → P0/P1 (x 16 Bit), P2
GETXY:  jsr GETW
        stx P0
        sta P1
        jsr COMBYT
        stx P2
        rts

; Zeichenkettenausdruck auswerten und über DATA an den Pico schicken, mit 0 abgeschlossen
SENDST: jsr FRMEVL
        jsr FRESTR              ; A = Länge, X/Y = Adresse
        stx POKER
        sty POKER+1
        tax
        ldy #0
@l:     txa
        beq @ende
        lda (POKER),y
        sta DATA
        iny
        dex
        jmp @l
@ende:  sta DATA                ; A = 0
        rts

; ---------------------------------------------------------------- Bildschirm
XCLS:   lda #$01
        jsr PCMD
        lda #0
        sta TRMPOS
        rts

XCOLOR: jsr GETBYT
        stx P0
        lda #255
        sta P2
        ldx #1
        jsr OPTBYT
        bcc @go
        lda #255
        ldx #2
        jsr OPTBYT
@go:    lda #$02
        jmp PCMD

XLOCAT: jsr GETBYT
        stx CURX
        jsr COMBYT
        stx CURY
        lda CURX                ; der Pico begrenzt auf 0–39
        sta TRMPOS
        rts

XMODE:  jsr GETBYT
        stx P0
        lda #$03
        jsr PCMD
        lda #0
        sta TRMPOS
        rts

; ---------------------------------------------------------------- Grafik (Farbe 255 = Vordergrund)
XPLOT:  jsr GETXY
        lda #255
        ldx #3
        jsr OPTBYT
        lda #$04
        jmp PCMD

; x1,y1,x2,y2 → P0–P5
GETBOX: jsr GETXY
        jsr CHKCOM
        jsr GETW
        stx P3
        sta P4
        jsr COMBYT
        stx P5
        rts

XLINE:  jsr GETBOX
        lda #255
        ldx #6
        jsr OPTBYT
        lda #$05
        jmp PCMD

XBOX:   jsr GETBOX
        lda #0
        sta P7
        lda #255
        ldx #6
        jsr OPTBYT
        bcc @go
        lda #0
        ldx #7
        jsr OPTBYT
@go:    lda #$06
        jmp PCMD

XCIRCL: jsr GETXY
        jsr COMBYT
        stx P3
        lda #255
        ldx #4
        jsr OPTBYT
        lda #$07
        jmp PCMD

; ---------------------------------------------------------------- Ton
XSOUND: jsr GETBYT
        stx P0
        jsr CHKCOM
        jsr GETW
        stx P1
        sta P2
        jsr COMBYT
        stx P3
        lda #15
        ldx #4
        jsr OPTBYT
        lda #$10
        jmp PCMD

XPLAY:  jsr SENDST
        lda #$11
        jmp PCMD

XQUIET: lda #$12
        jmp PCMD

; ---------------------------------------------------------------- Dateien (SD-Karte, Kanal 0)
; Dateifehler A (1–5) melden: Kanal schließen, "?FILE NOT FOUND ERROR [IN zeile]"
FERR:   pha
        jsr CLOSE0
        pla
        cmp #6
        bcc @ok
        lda #6
@ok:    tay
        ldx #0
@such:  dey
        beq @gef
@skip:  lda FEMSG,x
        inx
        cmp #0
        bne @skip
        beq @such
@gef:   txa
        pha
        jsr CRDO
        jsr OUTQST
        pla
        tax
@aus:   lda FEMSG,x
        beq @fertig
        jsr OUTDO
        inx
        bne @aus
@fertig:
        jmp TYPERR              ; " ERROR", Zeilennummer, Stapel zurücksetzen, OK

FEMSG:  .byte "FILE NOT FOUND", 0
        .byte "NO CARD", 0
        .byte "DISK FULL", 0
        .byte "FILE OPEN", 0
        .byte "END OF FILE", 0
        .byte "FILE", 0

CLOSE0: lda #0
        sta P0
        lda #$21
        jmp PCMD

; Name über DATA senden und Kanal 0 öffnen, A = Art (0 lesen, 1 schreiben)
OPEN0:  pha
        jsr SENDST
        pla
        sta P1
        lda #0
        sta P0
        lda #$20
        jsr PCMD
        lda P0
        beq *+5
        jmp FERR
        rts

; Programm in TXTTAB laden; danach Variablen löschen, Zeilen verketten, OK
XLOAD:  lda #0
        jsr OPEN0
        lda TXTTAB
        sta POKER
        lda TXTTAB+1
        sta POKER+1
@blk:   lda #0
        sta P0
        lda #255
        sta P1
        lda #$22
        jsr PCMD
        lda P0
        bne @ende               ; Dateiende
        lda POKER+1
        cmp #$BF                ; Platz bis $C000 reicht für einen Block nicht mehr
        bcc @platz
        jsr CLOSE0
        jmp OMERR
@platz: ldx P1
        ldy #0
@kopie: lda DATA
        sta (POKER),y
        iny
        dex
        bne @kopie
        tya
        clc
        adc POKER
        sta POKER
        bcc @blk
        inc POKER+1
        bne @blk
@ende:  jsr CLOSE0
        lda POKER
        sta VARTAB
        lda POKER+1
        sta VARTAB+1
        jsr LNKPRG
        jsr RUNC
        jmp READY

; Programm TXTTAB … VARTAB-1 speichern, in Blöcken zu 255 Bytes
XSAVE:  lda #1
        jsr OPEN0
        lda TXTTAB
        sta POKER
        lda TXTTAB+1
        sta POKER+1
        ldx #0
@l:     lda POKER
        cmp VARTAB
        lda POKER+1
        sbc VARTAB+1
        bcs @rest
        ldy #0
        lda (POKER),y
        sta DATA
        inc POKER
        bne @w
        inc POKER+1
@w:     inx
        cpx #255
        bne @l
        jsr WFLUSH
        ldx #0
        beq @l
@rest:  txa
        beq @zu
        jsr WFLUSH
@zu:    jmp CLOSE0

WFLUSH: lda #0
        sta P0
        lda #$23
        jsr PCMD
        lda P0
        beq *+5
        jmp FERR
        rts

; Verzeichnis zeigen, optional mit Muster
XDIR:   beq @leer               ; Befehlsende (0 oder ":")
        jsr SENDST
        jmp @los
@leer:  lda #0
        sta DATA
@los:   lda #$24
        jsr PCMD
@zeich: lda DATA
        beq @ende
        cmp #13
        bne @aus
        jsr CRDO
        jmp @zeich
@aus:   jsr OUTDO
        jmp @zeich
@ende:  rts

XKILL:  jsr SENDST
        lda #$25
        jsr PCMD
        lda P0
        beq @ok
        jmp FERR
@ok:    rts
