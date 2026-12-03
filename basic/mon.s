; Bitfang 65 – Maschinensprache-Monitor (im Stil der C64-Monitore). Aufruf aus BASIC mit MON,
; außerdem bei jedem BRK. Zahlen sind hexadezimal, ein "$" davor ist erlaubt.
;
;   M aaaa [bbbb]          Speicher zeigen          :aaaa xx xx …   Bytes schreiben
;   D [aaaa [bbbb]]        disassemblieren          ,aaaa …         Zeile neu assemblieren
;   A aaaa befehl          assemblieren (danach Eingabe der nächsten Adresse vorgegeben)
;   R                      Register zeigen          ;pppp sr ac xr yr sp   Register setzen
;   G [aaaa]               starten (RTS kehrt in den Monitor zurück)
;   F aaaa bbbb xx         füllen                   T aaaa bbbb cccc       kopieren
;   L "name" [aaaa]        laden (die ersten 2 Bytes der Datei sind die Ladeadresse)
;   S "name" aaaa bbbb     speichern, bbbb ist das erste Byte NACH dem Bereich
;   X                      zurück zu BASIC
;
; Bildschirmzeilen von M, D und R lassen sich mit dem Editor ändern und mit RETURN übernehmen.
; Lizenz: MIT (siehe LICENSE-SOFTWARE).

        .setcpu "6502"
        .importzp TRMPOS, POKER
        .import READY, STKINI, FRMNUM, GETADR, PCMD
        .export XMON, XSYS, MIRQ

KSTAT   = $C001
CHROUT  = $C002
P0      = $C004
P1      = $C005
CMD     = $C00C
DATA    = $C00D
CURX    = $C00E
BUF     = $0200

; Zero-Page $F2–$FE (BASIC belegt $00–$96, $F0/$F1 ist der Zeiger auf die Schlüsselwörter)
ADR     = $F2
ADR2    = $F4
ADR3    = $F6
VAL     = $F8
NDIG    = $FA
MODE    = $FB
MNI     = $FC
CNT     = $FD
TMP     = $FE

; Gesicherte Register hinter dem Eingabepuffer
RPCH    = $02F0
RPCL    = $02F1
RSR     = $02F2
RAC     = $02F3
RXR     = $02F4
RYR     = $02F5
RSP     = $02F6

        .segment "BIOS"

; ---------------------------------------------------------------- Einstiege
; BASIC: SYS adresse – Maschinenprogramm aufrufen, RTS kehrt zu BASIC zurück
XSYS:   jsr FRMNUM
        jsr GETADR
        jmp (POKER)

; BASIC: MON
XMON:   tsx
        stx RSP
        ldx #S_MON
        jsr PRSTR
        jsr REGS
        jmp MLOOP

; IRQ/BRK: Ein IRQ kehrt sofort zurück, BRK öffnet den Monitor mit den Registern
MIRQ:   pha
        txa
        pha
        tya
        pha
        tsx
        lda $0104,x             ; gesichertes Statusregister
        and #$10
        bne @brk
        pla
        tay
        pla
        tax
        pla
        rti
@brk:   pla
        sta RYR
        pla
        sta RXR
        pla
        sta RAC
        pla
        sta RSR
        pla
        sta RPCL
        pla
        sta RPCH
        tsx
        stx RSP
        cld
        jsr PRCR
        ldx #S_BRK
        jsr PRSTR
        jsr REGS
        ; weiter in MLOOP

; ---------------------------------------------------------------- Hauptschleife
MLOOP:  ldx #$F8
        txs
        lda CURX                ; Prompt immer am Zeilenanfang
        beq @p
        jsr PRCR
@p:     lda #'.'
        jsr PUTC
MLOOP2: jsr MINPUT
        ldx #0
@sk:    lda BUF,x
        cmp #'.'
        beq @n
        cmp #' '
        bne @c
@n:     inx
        bne @sk
@c:     cmp #0
        beq MLOOP
        inx
        ldy #NCMD-1
@f:     cmp CMDCH,y
        beq MGO
        dey
        bpl @f
MERR:   lda #'?'
        jsr PUTC
        jsr PRCR
        jmp MLOOP
MGO:    lda CMDHI,y
        pha
        lda CMDLO,y
        pha
        rts

CMDCH:  .byte "MDA:,R;GFTLSX"
NCMD    = * - CMDCH
CMDLO:  .lobytes C_M-1, C_D-1, C_A-1, C_COL-1, C_COM-1, C_R-1, C_SEMI-1, C_G-1, C_F-1, C_T-1, C_L-1, C_S-1, C_X-1
CMDHI:  .hibytes C_M-1, C_D-1, C_A-1, C_COL-1, C_COM-1, C_R-1, C_SEMI-1, C_G-1, C_F-1, C_T-1, C_L-1, C_S-1, C_X-1

; Zeile über den Bildschirmeditor holen (ganze Zeile, mit Vorgabe), Kleinbuchstaben → groß
MINPUT: lda #1
        sta P0
        lda #$09
        jsr PCMD
        ldx #0
@l:     lda DATA
        cmp #'a'
        bcc @s
        cmp #'z'+1
        bcs @s
        and #$DF
@s:     sta BUF,x
        beq @e
        inx
        cpx #239
        bcc @l
        lda #0
        sta BUF,x
@e:     rts

; ---------------------------------------------------------------- Ausgabe
PUTC:   sta CHROUT
        rts
PRCR:   lda #13
        bne PUTC
PRSPC:  lda #' '
        bne PUTC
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
        bne PUTC
PRADR:  lda ADR+1
        jsr PRHEX
        lda ADR
        jmp PRHEX
PRSTR:  lda STRS,x
        beq @e
        jsr PUTC
        inx
        bne PRSTR
@e:     rts

STRS:
S_MON   = * - STRS
        .byte "MONITOR", 13, 0
S_BRK   = * - STRS
        .byte "BRK", 13, 0
S_REG   = * - STRS
        .byte "   PC  SR AC XR YR SP", 13, ".;", 0
S_FERR  = * - STRS
        .byte "?FILE ERROR ", 0

; STOP gedrückt? Z = 0 wenn ja
STOPQ:  lda KSTAT
        and #$40
        rts

; A zu ADR addieren; C = 1, wenn ADR über $FFFF hinausläuft
ADDADR: clc
        adc ADR
        sta ADR
        bcc @r
        inc ADR+1
        bne @n
        sec
        rts
@n:     clc
@r:     rts

; ---------------------------------------------------------------- Eingabe zerlegen
SKIPSP: lda BUF,x
        cmp #' '
        beq @n
        cmp #','
        bne @r
@n:     inx
        bne SKIPSP
@r:     rts

; Hexzahl ab BUF,X lesen → VAL, NDIG = Anzahl Ziffern; C = 1, wenn keine Ziffer da war
GETHEX: jsr SKIPSP
        lda #0
        sta VAL
        sta VAL+1
        sta NDIG
        lda BUF,x
        cmp #'$'
        bne @l
        inx
@l:     lda BUF,x
        jsr HEXDIG
        bcs @e
        ldy #4
@sh:    asl VAL
        rol VAL+1
        dey
        bne @sh
        ora VAL
        sta VAL
        inc NDIG
        inx
        bne @l
@e:     lda NDIG
        cmp #1                  ; C = 0 wenn keine Ziffer
        bcc @keine
        clc
        rts
@keine: sec
        rts

HEXDIG: cmp #'0'
        bcc @bad
        cmp #'9'+1
        bcc @dig
        cmp #'A'
        bcc @bad
        cmp #'F'+1
        bcs @bad
        sbc #'A'-11             ; C = 0: zieht eins mehr ab
        clc
        rts
@dig:   sbc #'0'-1
        clc
        rts
@bad:   sec
        rts

; Hexzahl muss folgen, sonst Fehler
NEED:   jsr GETHEX
        bcs @err
        rts
@err:   jmp MERR

NEEDA:  jsr NEED
        lda VAL
        sta ADR
        lda VAL+1
        sta ADR+1
        rts

; ---------------------------------------------------------------- M, :
C_M:    jsr NEEDA
        jsr GETHEX
        bcc @bis
        lda ADR                 ; ohne Ende: 16 Zeilen
        clc
        adc #$78
        sta VAL
        lda ADR+1
        adc #0
        sta VAL+1
        bcc @bis
        lda #$FF
        sta VAL
        sta VAL+1
@bis:   lda VAL
        sta ADR2
        lda VAL+1
        sta ADR2+1
@l:     jsr MLINE
        lda #8
        jsr ADDADR
        bcs @x
        jsr STOPQ
        bne @x
        lda ADR2
        cmp ADR
        lda ADR2+1
        sbc ADR+1
        bcs @l
@x:     jmp MLOOP

MLINE:  lda #'.'
        jsr PUTC
        lda #':'
        jsr PUTC
        jsr PRADR
        ldy #0
@b:     jsr PRSPC
        lda (ADR),y
        jsr PRHEX
        iny
        cpy #8
        bne @b
        jsr PRSPC
        ldy #0
@a:     lda (ADR),y
        cmp #32
        bcc @dot
        cmp #128
        bcc @ok
        cmp #160
        bcs @ok
@dot:   lda #'.'
@ok:    jsr PUTC
        iny
        cpy #8
        bne @a
        jmp PRCR

C_COL:  jsr NEEDA
        lda #0
        sta CNT
@l:     jsr GETHEX
        bcs @e
        ldy CNT
        lda VAL
        sta (ADR),y
        inc CNT
        lda CNT
        cmp #8
        bne @l
@e:     jmp MLOOP

; ---------------------------------------------------------------- R, ;, G, X
C_R:    jsr REGS
        jmp MLOOP

REGS:   ldx #S_REG
        jsr PRSTR
        lda RPCH
        jsr PRHEX
        lda RPCL
        jsr PRHEX
        ldx #2
@l:     jsr PRSPC
        lda RPCH,x
        jsr PRHEX
        inx
        cpx #7
        bne @l
        jmp PRCR

C_SEMI: jsr GETHEX
        bcs @e
        lda VAL+1
        sta RPCH
        lda VAL
        sta RPCL
        lda #2
        sta CNT
@l:     jsr GETHEX
        bcs @e
        ldy CNT
        lda VAL
        sta RPCH,y
        inc CNT
        lda CNT
        cmp #7
        bne @l
@e:     jmp MLOOP

C_G:    jsr GETHEX
        bcs @go
        lda VAL
        sta RPCL
        lda VAL+1
        sta RPCH
@go:    lda #>(MONRET-1)
        pha
        lda #<(MONRET-1)
        pha
        lda RPCH
        pha
        lda RPCL
        pha
        lda RSR
        pha
        lda RAC
        ldx RXR
        ldy RYR
        rti

MONRET: php
        sta RAC
        stx RXR
        sty RYR
        pla
        sta RSR
        tsx
        stx RSP
        cld
        jmp MLOOP

C_X:    lda #0
        sta TRMPOS
        jsr STKINI
        jmp READY

; ---------------------------------------------------------------- F, T
C_F:    jsr NEEDA
        jsr NEED
        lda VAL
        sta ADR2
        lda VAL+1
        sta ADR2+1
        jsr NEED
        lda VAL
        sta TMP
        ldy #0
@l:     lda TMP
        sta (ADR),y
        lda ADR
        cmp ADR2
        bne @n
        lda ADR+1
        cmp ADR2+1
        beq @e
@n:     inc ADR
        bne @l
        inc ADR+1
        bne @l
@e:     jmp MLOOP

C_T:    jsr NEEDA
        jsr NEED
        lda VAL
        sta ADR2
        lda VAL+1
        sta ADR2+1
        jsr NEED
        lda VAL
        sta ADR3
        lda VAL+1
        sta ADR3+1
        ldy #0
        lda ADR3                ; Ziel unterhalb der Quelle: vorwärts kopieren
        cmp ADR
        lda ADR3+1
        sbc ADR+1
        bcc @fl
        lda ADR2                ; sonst rückwärts: Ziel-Ende = Ziel + (Ende - Anfang)
        sec
        sbc ADR
        sta VAL
        lda ADR2+1
        sbc ADR+1
        sta VAL+1
        lda ADR3
        clc
        adc VAL
        sta ADR3
        lda ADR3+1
        adc VAL+1
        sta ADR3+1
@bl:    lda (ADR2),y
        sta (ADR3),y
        lda ADR2
        cmp ADR
        bne @bn
        lda ADR2+1
        cmp ADR+1
        beq @e
@bn:    lda ADR2
        bne @b1
        dec ADR2+1
@b1:    dec ADR2
        lda ADR3
        bne @b2
        dec ADR3+1
@b2:    dec ADR3
        jmp @bl
@fl:    lda (ADR),y
        sta (ADR3),y
        lda ADR
        cmp ADR2
        bne @fn
        lda ADR+1
        cmp ADR2+1
        beq @e
@fn:    inc ADR
        bne @f1
        inc ADR+1
@f1:    inc ADR3
        bne @fl
        inc ADR3+1
        jmp @fl
@e:     jmp MLOOP

; ---------------------------------------------------------------- D
C_D:    jsr GETHEX
        bcs @weiter             ; ohne Adresse: dort weitermachen, wo D aufgehört hat
        lda VAL
        sta ADR
        lda VAL+1
        sta ADR+1
@weiter:
        jsr GETHEX
        bcs @zwanzig
        lda VAL
        sta ADR2
        lda VAL+1
        sta ADR2+1
        lda #0
        beq @start
@zwanzig:
        lda #$FF
        sta ADR2
        sta ADR2+1
        lda #20
@start: sta CNT
@l:     jsr DLINE
        bcs @x
        jsr STOPQ
        bne @x
        lda CNT
        beq @chk
        dec CNT
        beq @x
@chk:   lda ADR2
        cmp ADR
        lda ADR2+1
        sbc ADR+1
        bcs @l
@x:     jmp MLOOP

; Eine Zeile ".,aaaa xx xx xx  LDA $1234,X"; der Befehl steht immer in Spalte 17
DLINE:  lda #'.'
        jsr PUTC
        lda #','
        jsr PUTC
        jsr PRADR
        jsr PRSPC
        ldy #0
        lda (ADR),y
        tax
        lda OPMN,x
        sta MNI
        lda OPMD,x
        sta MODE
        tax
        lda MDLEN,x
        sta TMP
        ldy #0
@b:     cpy TMP
        beq @pb
        bcs @sp
@pb:    lda (ADR),y
        jsr PRHEX
        jsr PRSPC
        jmp @nx
@sp:    jsr PRSPC
        jsr PRSPC
        jsr PRSPC
@nx:    iny
        cpy #3
        bne @b
        jsr PRSPC
        ldx MNI
        lda MN1,x
        jsr PUTC
        lda MN2,x
        jsr PUTC
        lda MN3,x
        jsr PUTC
        ldx MODE
        bne @mit
        jmp @end
@mit:
        jsr PRSPC
        lda MDPRE,x
        beq @np
        jsr PUTC
@np:    cpx #1
        bne @n1
        lda #'A'
        jsr PUTC
        jmp @suf
@n1:    cpx #12
        bne @n2
        lda #'$'                ; Sprungziel = Adresse + 2 + Abstand
        jsr PUTC
        ldy #1
        lda (ADR),y
        sta NDIG
        lda ADR
        clc
        adc #2
        sta VAL
        lda ADR+1
        adc #0
        sta VAL+1
        lda VAL
        clc
        adc NDIG
        sta VAL
        lda NDIG
        and #$80
        beq @pos
        lda #$FF
@pos:   adc VAL+1
        jsr PRHEX
        lda VAL
        jsr PRHEX
        jmp @end
@n2:    lda #'$'
        jsr PUTC
        lda TMP
        cmp #2
        bne @one
        ldy #2
        lda (ADR),y
        jsr PRHEX
@one:   ldy #1
        lda (ADR),y
        jsr PRHEX
@suf:   ldx MODE
        lda SUF1,x
        beq @end
        jsr PUTC
        lda SUF2,x
        beq @end
        jsr PUTC
        lda SUF3,x
        beq @end
        jsr PUTC
@end:   jsr PRCR
        ldx TMP
        inx
        txa
        jmp ADDADR

; ---------------------------------------------------------------- A und ,
C_A:    jsr NEEDA
        jsr SKIPSP
        lda BUF,x
        bne @asm
        jmp MLOOP               ; leere Zeile beendet das Assemblieren
@asm:   jsr ASM
        lda #'.'                ; nächste Zeile vorgeben
        jsr PUTC
        lda #'A'
        jsr PUTC
        jsr PRSPC
        jsr PRADR
        jsr PRSPC
        jmp MLOOP2

; Zeile aus D geändert: Befehl ab Spalte 17 neu assemblieren
C_COM:  jsr NEEDA
        ldx #0
@c:     lda BUF,x
        beq @x
        inx
        cpx #17
        bne @c
        jsr ASM
@x:     jmp MLOOP

; Befehl ab BUF,X an ADR assemblieren, ADR dahinter setzen
ASM:    jsr SKIPSP
        ldy #56
@m:     lda BUF,x
        cmp MN1,y
        bne @n
        lda BUF+1,x
        cmp MN2,y
        bne @n
        lda BUF+2,x
        cmp MN3,y
        beq @f
@n:     dey
        bne @m
        jmp MERR
@f:     sty MNI
        inx
        inx
        inx
        jsr SKIPSP
        lda #0
        sta VAL
        sta VAL+1
        lda BUF,x
        bne @op
        jmp @mode               ; A = 0: implizit
@op:    cmp #'#'
        bne @nimm
        inx
        jsr NEED
        lda #2
        jmp @mode
@nimm:  cmp #'('
        bne @nind
        inx
        jsr NEED
        lda BUF,x
        cmp #','
        bne @ind2
        lda BUF+1,x
        cmp #'X'
        bne @bad
        lda BUF+2,x
        cmp #')'
        bne @bad
        lda #10
        bne @mode
@ind2:  cmp #')'
        bne @bad
        lda BUF+1,x
        cmp #','
        bne @ind
        lda BUF+2,x
        cmp #'Y'
        bne @bad
        lda #11
        bne @mode
@ind:   lda #9
        bne @mode
@nind:  cmp #'A'
        bne @num
        lda BUF+1,x
        beq @acc
        cmp #' '
        bne @num
@acc:   lda #1
        bne @mode
@num:   jsr NEED
        lda #3
        ldy NDIG
        cpy #3
        bcs @abs
        ldy VAL+1
        beq @zp
@abs:   lda #6
@zp:    sta MODE
        lda BUF,x
        cmp #','
        bne @find
        lda BUF+1,x
        cmp #'X'
        beq @xi
        cmp #'Y'
        bne @bad
        inc MODE
@xi:    inc MODE
        jmp @find
@bad:   jmp MERR
@mode:  sta MODE
@find:  jsr LOOKUP
        bcc @found
        lda MODE                ; Ersatzarten: zp → abs → relativ, implizit → Akku
        cmp #3
        bcc @m0
        cmp #6
        bcs @m6
        adc #3
        sta MODE
        jmp @find
@m6:    bne @bad
        lda #12
        sta MODE
        bne @find
@m0:    cmp #0
        bne @bad
        lda #1
        sta MODE
        bne @find
@found: ldy #0
        sta (ADR),y
        ldx MODE
        cpx #12
        bne @nrel
        lda ADR                 ; Abstand = Ziel - (Adresse + 2)
        clc
        adc #2
        sta ADR3
        lda ADR+1
        adc #0
        sta ADR3+1
        lda VAL
        sec
        sbc ADR3
        sta VAL
        lda VAL+1
        sbc ADR3+1
        beq @fw
        cmp #$FF
        bne @bad
        lda VAL
        bpl @bad
        bmi @st
@fw:    lda VAL
        bmi @bad
@st:    ldy #1
        sta (ADR),y
        lda #2
        jmp ADDADR
@nrel:  lda MDLEN,x
        sta TMP
        beq @dn
        ldy #1
        lda VAL
        sta (ADR),y
        lda TMP
        cmp #2
        bne @dn
        iny
        lda VAL+1
        sta (ADR),y
@dn:    ldx TMP
        inx
        txa
        jmp ADDADR

; Opcode mit Mnemonic MNI und Adressierungsart MODE suchen: C = 0 und A = Opcode, sonst C = 1
LOOKUP: ldy #0
@l:     lda OPMN,y
        cmp MNI
        bne @n
        lda OPMD,y
        cmp MODE
        beq @f
@n:     iny
        bne @l
        sec
        rts
@f:     tya
        clc
        rts

; ---------------------------------------------------------------- L, S (SD-Karte, Kanal 0)
; "name" aus BUF über DATA an den Pico, mit 0 abgeschlossen
SNAME:  jsr SKIPSP
        lda BUF,x
        cmp #'"'
        bne @bad
        inx
@l:     lda BUF,x
        beq @e
        inx
        cmp #'"'
        beq @e
        sta DATA
        bne @l
@e:     lda #0
        sta DATA
        rts
@bad:   jmp MERR

MOPEN:  sta P1
        lda #0
        sta P0
        sta CNT
        lda #$20
        jsr PCMD
        lda P0
        bne FILERR
        rts

FILERR: pha
        jsr CLOSE
        ldx #S_FERR
        jsr PRSTR
        pla
        jsr PRHEX
        jsr PRCR
        jmp MLOOP

CLOSE:  lda #0
        sta P0
        lda #$21
        jmp PCMD

C_S:    jsr SNAME
        jsr NEEDA
        jsr NEED
        lda VAL
        sta ADR2
        lda VAL+1
        sta ADR2+1
        lda #1
        jsr MOPEN
        lda ADR
        jsr WRB
        lda ADR+1
        jsr WRB
@l:     lda ADR
        cmp ADR2
        lda ADR+1
        sbc ADR2+1
        bcs @e
        ldy #0
        lda (ADR),y
        jsr WRB
        inc ADR
        bne @l
        inc ADR+1
        bne @l
@e:     jsr WFL
        jsr CLOSE
        jmp MLOOP

WRB:    sta DATA
        inc CNT
        lda CNT
        cmp #255
        bne WRTS
WFL:    lda CNT
        beq WRTS
        lda #0
        sta P0
        sta CNT
        lda #$23
        jsr PCMD
        lda P0
        beq WRTS
        jmp FILERR
WRTS:   rts

C_L:    jsr SNAME
        jsr GETHEX
        php                     ; C = 1: Ladeadresse aus der Datei
        lda #0
        jsr MOPEN
        jsr RDB
        bcs @leer
        sta ADR
        jsr RDB
        bcs @leer
        sta ADR+1
        plp
        bcs @adr
        lda VAL
        sta ADR
        lda VAL+1
        sta ADR+1
@adr:   jsr PRADR
        lda #'-'
        jsr PUTC
@l:     jsr RDB
        bcs @ende
        ldy #0
        sta (ADR),y
        inc ADR
        bne @l
        inc ADR+1
        bne @l
@ende:  jsr PRADR
        jsr PRCR
        jsr CLOSE
        jmp MLOOP
@leer:  lda #5
        jmp FILERR

; nächstes Byte der Datei: C = 0 und A = Byte, C = 1 am Ende
RDB:    lda CNT
        bne @h
        lda #0
        sta P0
        lda #255
        sta P1
        lda #$22
        jsr PCMD
        lda P0
        bne @eof
        lda P1
        sta CNT
@h:     dec CNT
        lda DATA
        clc
        rts
@eof:   sec
        rts

        .include "montab.inc"
