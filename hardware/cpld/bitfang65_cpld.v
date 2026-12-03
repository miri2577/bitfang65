// Bitfang 65 – CPLD ATF1508AS: Speicherumschaltung, Chip-Selects, Apple-IIe-MMU, C64-PLA.
// Speicherkarten und Begründungen: docs/cpld.md.  Lizenz: CERN-OHL-S-2.0.
//
// Takt: /PHI0_OUT kommt direkt vom Pico und endet ca. 40 ns vor PHI2 an der CPU. Seine steigende
// Flanke übernimmt die Zustandsregister und beendet den Schreibimpuls, solange Adresse und Daten
// noch sicher anliegen (NMOS-6502 garantiert nach PHI2 nur 10 ns Haltezeit).
// /INH (vom Pico): Der Pico beantwortet diesen Lesezyklus selbst; RAM, ROM und alle
// Chip-Selects bleiben beim Lesen aus. Schreibzyklen sind davon nicht betroffen.

module bitfang65_cpld (
    input  wire [15:0] a,
    input  wire [2:0]  d,          // nur D0–D2 (C64-Port, eigene Register)
    input  wire        rw,         // 1 = Lesen
    input  wire        phi2,       // GCLK1
    input  wire        nphi0,      // GCLK2: /PHI0_OUT vom Pico
    input  wire        nreset,     // GCLR
    input  wire        ninh,       // OE1-Pin als Eingang
    input  wire [2:0]  mode,       // 0 eigen, 1 Apple IIe, 2 C64, 3 PET, 4 VIC-20
    input  wire [1:0]  sid2_adr,   // C64: 0 $D420, 1 $D500, 2 $DE00, 3 aus

    output wire        ram_ce_n, ram_oe_n, ram_we_n,
    output wire [18:16] ram_a,
    output wire        rom_ce_n, rom_oe_n, rom_we_n,
    output wire [18:14] rom_a,
    output wire        cs_cia1_n, cs_cia2_n, cs_via1_n, cs_via2_n, cs_acia_n, cs_sid1_n, cs_sid2_n,
    output wire [3:0]  exp_n
);
    localparam M_OWN = 3'd0, M_APPLE = 3'd1, M_C64 = 3'd2, M_PET = 3'd3, M_VIC = 3'd4;

    wire rd = rw, wr = ~rw;
    wire inh = ~ninh;

    // ------------------------------------------------------------ Zustand
    // Eigener Modus
    reg        fwin;       // Flashfenster $8000–$BFFF eingeblendet (lesen)
    reg        fwe;        // Flash im Fenster beschreibbar
    reg [1:0]  obank;      // RAM-Bank für $8000–$BFFF (physisch Bank 4..7)
    reg [4:0]  fpage;      // 16-KB-Flashseite im Schreibfenster
    // Apple IIe
    reg store80, ramrd, ramwrt, intcx, altzp, slotc3, page2, hires, intc8;
    reg lc_ram, lc_bank1, lc_pre, lc_wr;
    // C64
    reg [2:0]  c64_ddr, c64_port;

    wire [2:0] c64_eff = (c64_port & c64_ddr) | ~c64_ddr;   // Eingänge lesen 1 (Pull-ups)
    wire loram = c64_eff[0], hiram = c64_eff[1], charen = c64_eff[2];

    wire [3:0] hi = a[15:12];
    wire io_c0  = a[15:8] == 8'hC0;

    always @(posedge nphi0 or negedge nreset) begin
        if (!nreset) begin
            fwin <= 0; fwe <= 0; obank <= 0; fpage <= 0;
            store80 <= 0; ramrd <= 0; ramwrt <= 0; intcx <= 0; altzp <= 0; slotc3 <= 0;
            page2 <= 0; hires <= 0; intc8 <= 0;
            lc_ram <= 0; lc_bank1 <= 0; lc_pre <= 0; lc_wr <= 1;   // IIe-Reset: ROM lesen, RAM schreiben, Bank 2
            c64_ddr <= 0; c64_port <= 0;
        end else begin
            case (mode)
            M_OWN: begin
                if (wr && a[15:3] == 13'h181A) begin fwin <= d[0]; obank <= d[2:1]; end   // $C0D0–$C0D7
                if (wr && a[15:3] == 13'h181B) fwe <= d[0];                                  // $C0D8–$C0DF
                if (wr && a[15:5] == 11'b1100_0000_111) fpage <= a[4:0];      // $C0E0–$C0FF
            end
            M_APPLE: begin
                if (wr && a[15:4] == 12'hC00) case (a[3:0])
                    4'h0: store80 <= 0; 4'h1: store80 <= 1;
                    4'h2: ramrd   <= 0; 4'h3: ramrd   <= 1;
                    4'h4: ramwrt  <= 0; 4'h5: ramwrt  <= 1;
                    4'h6: intcx   <= 0; 4'h7: intcx   <= 1;
                    4'h8: altzp   <= 0; 4'h9: altzp   <= 1;
                    4'hA: slotc3  <= 0; 4'hB: slotc3  <= 1;
                    default: ;
                endcase
                if (a[15:1] == 15'h602A) page2 <= a[0];                     // $C054/$C055
                if (a[15:1] == 15'h602B) hires <= a[0];                     // $C056/$C057
                if (a[15:4] == 12'hC08) begin                               // Language Card
                    lc_bank1 <= a[3];
                    lc_ram   <= a[1] == a[0];
                    if (!a[0]) begin lc_pre <= 0; lc_wr <= 0; end
                    else if (rd) begin lc_wr <= lc_wr | lc_pre; lc_pre <= 1; end
                    else lc_pre <= 0;
                end
                if (a == 16'hCFFF) intc8 <= 0;
                else if (hi == 4'hC && a[11:8] == 4'h3 && !slotc3 && !intcx) intc8 <= 1;
            end
            M_C64: begin
                if (wr && a == 16'h0000) c64_ddr  <= d;
                if (wr && a == 16'h0001) c64_port <= d;
            end
            default: ;
            endcase
        end
    end

    // ------------------------------------------------------------ Dekodierung
    reg       ram_r, ram_w;       // RAM bei Lesen / Schreiben
    reg [2:0] bank;               // RAM-Bank (64 KB)
    reg       rom_r, rom_w;
    reg [4:0] rpage;              // Flash-Seite (16 KB) = rom_a[18:14]
    reg cia1, cia2, via1, via2, acia, sid1, sid2;
    reg [3:0] ex;

    // Apple IIe: Hilfssignale
    wire ap_txt  = a[15:10] == 6'b000001;                       // $0400–$07FF
    wire ap_hgr  = a[15:13] == 3'b001;                          // $2000–$3FFF
    wire ap_zp   = a[15:9] == 7'd0;                             // $0000–$01FF
    wire ap_lc   = hi >= 4'hD;
    wire ap_aux_main = (store80 && (ap_txt || (hires && ap_hgr))) ? page2 : (rd ? ramrd : ramwrt);
    wire ap_aux  = (ap_zp || ap_lc) ? altzp : ap_aux_main;
    wire ap_int  = intcx || (a[11:8] == 4'h3 && !slotc3) || (a[11] && intc8);   // interner ROM in $C100–$CFFF

    // C64: SID-Lage
    wire c64_sid2 = (sid2_adr == 2'd0 && a[15:5] == 11'b1101_0100_001)       // $D420
                 || (sid2_adr == 2'd1 && a[15:5] == 11'b1101_0101_000)       // $D500
                 || (sid2_adr == 2'd2 && a[15:5] == 11'b1101_1110_000);      // $DE00
    wire c64_io = (loram || hiram) && charen;

    always @* begin
        ram_r = 0; ram_w = 0; bank = 3'd0; rom_r = 0; rom_w = 0;
        rpage = {mode, a[15:14]};
        {cia1, cia2, via1, via2, acia, sid1, sid2} = 7'b0; ex = 4'b0;
        case (mode)
        M_OWN: begin
            if (!a[15]) begin ram_r = 1; ram_w = 1; end
            else if (hi < 4'hC) begin
                if (fwin) begin rom_r = 1; rom_w = 1; rpage = fpage; end
                else begin ram_r = 1; ram_w = 1; bank = {1'b1, obank}; end
            end else if (hi == 4'hC) begin
                if (io_c0) case (a[7:4])
                    4'h1: via1 = 1;  4'h2: via2 = 1;  4'h3: acia = 1;
                    4'h4: cia1 = 1;  4'h5: cia2 = 1;
                    4'h6, 4'h7: sid1 = 1;  4'h8, 4'h9: sid2 = 1;
                    4'hA, 4'hB: ex[0] = 1;  4'hC: ex[1] = 1;
                    default: ;                                   // $C000 Pico, $C0D0–$C0FF Register
                endcase
                else if (!a[11]) ex[2] = 1;                       // $C100–$C7FF
                else ex[3] = 1;                                  // $C800–$CFFF
            end else begin rom_r = 1; ram_w = 1; end             // $D000–$FFFF: ROM, Schreiben ins RAM darunter
        end
        M_APPLE: begin
            bank = {2'b00, ap_aux};
            if (hi < 4'hC) begin ram_r = 1; ram_w = 1; end
            else if (hi == 4'hC) begin
                if (io_c0) begin
                    if (a[7:3] == 5'b10101) acia = 1;            // $C0A8–$C0AF  Slot 2 Super Serial
                    if (a[7:4] == 4'hD) ex[0] = 1;               // $C0D0–$C0DF  Slot 5
                    if (a[7:4] == 4'hF) ex[1] = 1;               // $C0F0–$C0FF  Slot 7
                end else if (!ap_int && a[11:8] == 4'h4) via2 = 1;   // $C400 Mockingboard (eine Hälfte)
                else begin rom_r = 1; if (!ap_int) rpage = {mode, 2'b10}; end   // Slot-ROMs ab Flash $8100
            end else begin                                       // $D000–$FFFF Language Card
                if (lc_ram) ram_r = 1; else rom_r = 1;
                ram_w = lc_wr;
                if (lc_bank1 && hi == 4'hD) bank = {2'b01, ap_aux};
            end
        end
        M_C64: begin
            if (hi == 4'hA || hi == 4'hB) begin
                ram_w = 1; if (loram && hiram) rom_r = 1; else ram_r = 1;
            end else if (hi == 4'hD && (loram || hiram)) begin
                if (!charen) begin ram_w = 1; rom_r = 1; end     // Zeichensatz-ROM
                else case (a[11:8])
                    4'h4, 4'h5, 4'h6, 4'h7: if (c64_sid2) sid2 = 1; else sid1 = 1;   // Spiegelungen bleiben beim SID 1
                    4'h8, 4'h9, 4'hA, 4'hB: begin ram_r = 1; ram_w = 1; bank = 3'd2; end   // Farb-RAM
                    4'hC: cia1 = 1;
                    4'hD: cia2 = 1;
                    4'hE: if (c64_sid2) sid2 = 1; else if (!a[7]) acia = (sid2_adr != 2'd2); else ex[0] = 1;
                    4'hF: ex[1] = 1;
                    default: ;                                   // $D000–$D3FF VIC-II im Pico
                endcase
            end else if (hi >= 4'hE) begin
                ram_w = 1; if (hiram) rom_r = 1; else ram_r = 1;
            end else begin ram_r = 1; ram_w = 1; end
        end
        M_PET: begin                                             // vorläufig
            if (hi < 4'h9) begin ram_r = 1; ram_w = 1; end
            else if (a[15:11] != 5'b11101) rom_r = 1;            // $E800–$EFFF Ein-/Ausgabe im Pico
        end
        M_VIC: begin                                             // vorläufig
            if (hi < 4'h8 || hi == 4'hA || hi == 4'hB) begin ram_r = 1; ram_w = 1; end
            else if (hi == 4'h8 || hi >= 4'hC) rom_r = 1;        // $9000–$9FFF Ein-/Ausgabe im Pico
        end
        default: ;
        endcase
    end

    // ------------------------------------------------------------ Ausgänge
    wire rd_ok = rd && !inh;
    wire ram_sel = rd ? (ram_r && !inh) : ram_w;
    wire rom_sel = rd ? (rom_r && !inh) : (rom_w && mode == M_OWN && fwe);
    assign ram_ce_n = ~(ram_sel && phi2);
    assign ram_oe_n = ~rd;
    wire wstb = wr && phi2 && !nphi0;                            // endet vor PHI2
    assign ram_we_n = ~wstb;
    assign ram_a    = bank;
    assign rom_ce_n = ~(rom_sel && phi2);
    assign rom_oe_n = ~rd;
    assign rom_we_n = ~wstb;
    assign rom_a    = rpage;

    wire ioq = rd_ok || wr;                                      // Chip-Selects nicht bei /INH-Lesezyklus
    assign cs_cia1_n = ~(cia1 && ioq);
    assign cs_cia2_n = ~(cia2 && ioq);
    assign cs_via1_n = ~(via1 && ioq);
    assign cs_via2_n = ~(via2 && ioq);
    assign cs_acia_n = ~(acia && ioq);
    assign cs_sid1_n = ~(sid1 && ioq);
    assign cs_sid2_n = ~(sid2 && ioq);
    assign exp_n     = ~(ex & {4{ioq}});
endmodule
