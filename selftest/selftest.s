; Bitfang 65 – Selbsttest-ROM für die Inbetriebnahme (eigener Modus, Flash-Abbild 0).
; Prüft der Reihe nach Zero-Page/Stapel, Pico, RAM (Bank 0 und 4–7), Flash, VIA, ACIA, CIA
; und zeigt danach Tastencodes an (mit kurzem Ton).
;
; Fortschritt ohne Bildschirm: VIA1 Port B ($C010) zeigt den POST-Code des laufenden Schritts
; (Tabelle in docs/selbsttest.md). Lizenz: MIT (siehe LICENSE-SOFTWARE).

        .setcpu "6502"

KBD     = $C000
KSTAT   = $C001
CHROUT  = $C002
STATUS  = $C003
P0      = $C004
P1      = $C005
P2      = $C006
P3      = $C007
P4      = $C008
CMD     = $C00C

VIA1    = $C010
VIA2    = $C020
ACIA    = $C030
CIA1    = $C040
CIA2    = $C050
POST    = VIA1                  ; ORB
POSTDIR = VIA1+2                ; DDRB

FWIN    = $C0D0                 ; D0 Flashfenster, D1–D2 RAM-Bank für $8000–$BFFF
FWE     = $C0D8
FPAGE   = $C0E0                 ; Schreiben auf $C0E0+n wählt Flashseite n

PTR     = $00                   ; Zero-Page (erst nach dem Zero-Page-Test benutzt)
SPAGE   = $02
EPAGE   = $03
INV     = $04
FEHLER  = $05                   ; Anzahl Fehler
PICO    = $06                   ; 1 = Pico antwortet
ID1     = $07
ID2     = $08
SUM     = $09                   ; 2 Bytes
TXT     = $0B                   ; 2 Bytes
BANK    = $0D

RAMCODE = $0300                 ; Flash-Kennung wird aus dem RAM gelesen

        .segment "CODE"

; ---------------------------------------------------------------- Start
RESET:  sei
        cld
        ldx #$FF
        txs
        lda #0
        sta FWIN
        sta FWE
        lda #$FF
        sta POSTDIR
        lda #$01
        sta POST

; Zero-Page und Stapel ($0000–$01FF) ohne RAM-Benutzung prüfen
        ldx #0
@zp1:   lda #$55
        sta $00,x
        sta $0100,x
        cmp $00,x
        bne ZPFAIL
        cmp $0100,x
        bne ZPFAIL
        lda #$AA
        sta $00,x
        sta $0100,x
        cmp $00,x
        bne ZPFAIL
        cmp $0100,x
        bne ZPFAIL
        inx
        bne @zp1
@zp2:   txa                     ; Adressmuster deckt vertauschte Adressleitungen auf
        sta $00,x
        eor #$FF
        sta $0100,x
        inx
        bne @zp2
@zp3:   txa
        cmp $00,x
        bne ZPFAIL
        eor #$FF
        cmp $0100,x
        bne ZPFAIL
        inx
        bne @zp3
        jmp ZPOK

ZPFAIL: lda #$E1                ; ohne RAM: Meldung direkt ausgeben und anhalten
        sta POST
        ldx #0
@m:     lda T_ZPF,x
        beq @halt
        sta CHROUT
        inx
        bne @m
@halt:  jmp @halt

ZPOK:   lda #0
        sta FEHLER

; ---------------------------------------------------------------- Pico
        lda #$02
        sta POST
        lda #0
        sta PICO
        lda #$FF                ; INFO
        sta CMD
        ldx #0
        ldy #0
@w:     lda STATUS
        bpl @da
        dex
        bne @w
        dey
        bne @w
        jmp @fehlt
@da:    lda P0
        cmp #1
        bne @fehlt
        inc PICO
        lda #$01                ; CLS
        jsr PCMD
@fehlt: ldx #<T_KOPF
        ldy #>T_KOPF
        jsr PUTS
        ldx #<T_PICO
        ldy #>T_PICO
        jsr PUTS
        lda PICO
        beq @nein
        ldx #<T_FW
        ldy #>T_FW
        jsr PUTS
        lda P1
        jsr PRHEX
        jsr OKZ
        jmp RAM0
@nein:  jsr FEHLT               ; ohne Pico sieht man das nur am POST-Code

; ---------------------------------------------------------------- RAM
RAM0:   lda #$03
        sta POST
        ldx #<T_RAM0
        ldy #>T_RAM0
        jsr PUTS
        lda #$02
        ldx #$80
        jsr RAMTST
        bcs @f
        jsr OKZ
        jmp RAMB
@f:     jsr FADR

RAMB:   lda #$04                ; Bank 4–7: zuerst Kennung je Bank (deckt Spiegelungen auf)
        sta POST
        ldx #<T_RAMB
        ldy #>T_RAMB
        jsr PUTS
        ldx #3
@sig:   jsr SETBNK
        txa
        ora #$A0
        sta $8000
        sta $BFFF
        dex
        bpl @sig
        ldx #3
@chk:   jsr SETBNK
        txa
        ora #$A0
        cmp $8000
        bne @spieg
        cmp $BFFF
        bne @spieg
        dex
        bpl @chk
        lda #0
        sta BANK
@bank:  ldx BANK
        jsr SETBNK
        lda #$80
        ldx #$C0
        jsr RAMTST
        bcs @fb
        inc BANK
        lda BANK
        cmp #4
        bne @bank
        jsr OKZ
        jmp FLASH
@spieg: stx BANK
        ldx #<T_SPIEG
        ldy #>T_SPIEG
        jsr PUTS
        jmp @nr
@fb:    jsr FADR
        ldx #<T_BANK
        ldy #>T_BANK
        jsr PUTS
@nr:    lda BANK
        clc
        adc #4
        jsr PRHEX
        jsr PRCR

; ---------------------------------------------------------------- Flash
FLASH:  ldx #0                  ; obank wieder 0 (BASIC erwartet das)
        jsr SETBNK
        lda #$05
        sta POST
        ldx #<T_FLASH
        ldy #>T_FLASH
        jsr PUTS
        ldx #FIDEND-FID-1       ; Kennung lesen: Routine ins RAM kopieren
@cp:    lda FID,x
        sta RAMCODE,x
        dex
        bpl @cp
        jsr RAMCODE
        lda ID1
        jsr PRHEX
        jsr PRSPC
        lda ID2
        jsr PRHEX
        lda ID1
        cmp #$BF
        bne @f
        lda ID2
        cmp #$B7
        bne @f
        jsr OKZ
        jmp SUMME
@f:     jsr FEHLZ

SUMME:  ldx #<T_SUM             ; 16-Bit-Summe über $D000–$FFFF zum Vergleich mit dem Abbild
        ldy #>T_SUM
        jsr PUTS
        lda #0
        sta SUM
        sta SUM+1
        sta PTR
        tay
        lda #$D0
        sta PTR+1
@l:     lda (PTR),y
        clc
        adc SUM
        sta SUM
        bcc @n
        inc SUM+1
@n:     iny
        bne @l
        inc PTR+1
        bne @l
        lda SUM+1
        jsr PRHEX
        lda SUM
        jsr PRHEX
        jsr PRCR

; ---------------------------------------------------------------- Bausteine (Register zurücklesen)
        lda #$06
        sta POST
        ldx #<T_VIA1
        ldy #>T_VIA1
        lda #<(VIA1+3)          ; DDRA
        jsr CHIP
        ldx #<T_VIA2
        ldy #>T_VIA2
        lda #<(VIA2+3)
        jsr CHIP
        lda #$07
        sta POST
        ldx #<T_ACIA
        ldy #>T_ACIA
        lda #<(ACIA+3)          ; Steuerregister
        jsr CHIP
        lda #$08
        sta POST
        ldx #<T_CIA1
        ldy #>T_CIA1
        lda #<(CIA1+2)          ; DDRA
        jsr CHIP
        ldx #<T_CIA2
        ldy #>T_CIA2
        lda #<(CIA2+2)
        jsr CHIP

; ---------------------------------------------------------------- Ergebnis und Tastentest
        lda FEHLER
        bne @schlecht
        lda #$00
        sta POST
        ldx #<T_ALLOK
        ldy #>T_ALLOK
        jsr PUTS
        jmp TASTEN
@schlecht:
        lda #$F0
        ora FEHLER
        sta POST
        ldx #<T_FEHL
        ldy #>T_FEHL
        jsr PUTS
        lda FEHLER
        jsr PRHEX
        jsr PRCR

TASTEN: ldx #<T_TAST
        ldy #>T_TAST
        jsr PUTS
@w:     lda KSTAT
        bpl @w
        lda KBD
        beq @w
        pha
        jsr PRHEX
        lda #'='
        sta CHROUT
        pla
        cmp #32
        bcc @steuer
        sta CHROUT
        jmp @ton
@steuer:
        lda #'.'
        sta CHROUT
@ton:   lda #' '
        sta CHROUT
        lda #0                  ; SOUND Stimme 0, 880 Hz, 5/60 s, Lautstärke 12
        sta P0
        lda #<880
        sta P1
        lda #>880
        sta P2
        lda #5
        sta P3
        lda #12
        sta P4
        lda #$10
        jsr PCMD
        jmp @w

; ---------------------------------------------------------------- Hilfen
; Pico-Befehl A, warten (nur wenn der Pico da ist)
PCMD:   sta CMD
        ldx #0
        ldy #0
@w:     lda STATUS
        bpl @r
        dex
        bne @w
        dey
        bne @w
@r:     rts

; RAM-Bank X (0–3 → physisch 4–7) für $8000–$BFFF, Flashfenster aus
SETBNK: txa
        asl
        sta FWIN
        rts

; Register-Prüfung: Text X/Y, A = Low-Byte der Registeradresse in $C0xx
CHIP:   pha
        jsr PUTS
        pla
        sta PTR
        lda #$C0
        sta PTR+1
        ldy #0
        lda #$55
        sta (PTR),y
        cmp (PTR),y
        bne @f
        lda #$AA
        sta (PTR),y
        cmp (PTR),y
        bne @f
        lda #0
        sta (PTR),y
        jmp OKZ
@f:     lda #0
        sta (PTR),y
        jmp FEHLT

; RAM-Test von Seite A bis vor Seite X: Muster (Adresse lo xor hi), dann invertiert.
; C = 0 in Ordnung; C = 1 Fehler, PTR = Adresse
RAMTST: sta SPAGE
        stx EPAGE
        lda #0
        sta INV
@pass:  jsr @init
@wr:    tya
        eor PTR+1
        eor INV
        sta (PTR),y
        iny
        bne @wr
        inc PTR+1
        lda PTR+1
        cmp EPAGE
        bne @wr
        jsr @init
@rd:    tya
        eor PTR+1
        eor INV
        cmp (PTR),y
        bne @err
        iny
        bne @rd
        inc PTR+1
        lda PTR+1
        cmp EPAGE
        bne @rd
        lda INV
        eor #$FF
        sta INV
        bne @pass
        clc
        rts
@err:   sty PTR
        sec
        rts
@init:  lda #0
        sta PTR
        tay
        lda SPAGE
        sta PTR+1
        rts

; Ausgabe
PUTS:   stx TXT
        sty TXT+1
        ldy #0
@l:     lda (TXT),y
        beq @e
        sta CHROUT
        iny
        bne @l
@e:     rts
PRCR:   lda #13
        sta CHROUT
        rts
PRSPC:  lda #' '
        sta CHROUT
        rts
PRHEX:  pha
        lsr
        lsr
        lsr
        lsr
        jsr @nib
        pla
        and #$0F
@nib:   cmp #10
        bcc @d
        adc #6
@d:     adc #'0'
        sta CHROUT
        rts
OKZ:    ldx #<T_OK
        ldy #>T_OK
        jmp PUTS
FEHLT:  inc FEHLER
        ldx #<T_FEHLT
        ldy #>T_FEHLT
        jmp PUTS
FEHLZ:  inc FEHLER
        ldx #<T_FEHLER
        ldy #>T_FEHLER
        jmp PUTS
FADR:   inc FEHLER              ; "FEHLER BEI aaaa"
        ldx #<T_BEI
        ldy #>T_BEI
        jsr PUTS
        lda PTR+1
        jsr PRHEX
        lda PTR
        jsr PRHEX
        jmp PRCR

; Flash-Kennung lesen (SST39SF040: $BF, $B7). Läuft als Kopie im RAM bei RAMCODE, weil das
; Flash im Kennungsmodus keine Befehle liefert. Seite 1 + $1555 = Flash $5555, Seite 0 + $2AAA = $2AAA.
FID:    lda #1
        sta FWE
        sta FWIN
        sta FPAGE+1
        lda #$AA
        sta $9555
        sta FPAGE
        lda #$55
        sta $AAAA
        sta FPAGE+1
        lda #$90
        sta $9555
        sta FPAGE
        lda $8000
        sta ID1
        lda $8001
        sta ID2
        lda #$F0                ; Kennungsmodus verlassen
        sta $8000
        lda #0
        sta FWE
        sta FWIN
        rts
FIDEND:

NMI:
IRQ:    rti

; ---------------------------------------------------------------- Texte
T_ZPF:  .byte 12, "ZERO-PAGE/STAPEL DEFEKT", 0
T_KOPF: .byte "BITFANG 65 SELBSTTEST", 13, 13, 0
T_PICO: .byte "PICO              ", 0
T_FW:   .byte "FW ", 0
T_RAM0: .byte "RAM BANK 0        ", 0
T_RAMB: .byte "RAM BANK 4-7      ", 0
T_SPIEG:.byte "SPIEGELUNG BANK ", 0
T_BANK: .byte "  IN BANK ", 0
T_FLASH:.byte "FLASH-KENNUNG     ", 0
T_SUM:  .byte "FLASH-SUMME D000- ", 0
T_VIA1: .byte "VIA1              ", 0
T_VIA2: .byte "VIA2              ", 0
T_ACIA: .byte "ACIA              ", 0
T_CIA1: .byte "CIA1              ", 0
T_CIA2: .byte "CIA2              ", 0
T_OK:   .byte " OK", 13, 0
T_FEHLT:.byte " FEHLT", 13, 0
T_FEHLER:.byte " FEHLER", 13, 0
T_BEI:  .byte "FEHLER BEI ", 0
T_ALLOK:.byte 13, "ALLES IN ORDNUNG", 13, 0
T_FEHL: .byte 13, "FEHLER: ", 0
T_TAST: .byte 13, "TASTEN DRUECKEN:", 13, 0

        .segment "VECTORS"
        .word NMI, RESET, IRQ
