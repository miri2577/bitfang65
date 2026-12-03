// Selbstprüfende Testbench für bitfang65_cpld.v
//   iverilog -g2012 -o tb.vvp tb_cpld.v bitfang65_cpld.v && vvp tb.vvp
`timescale 1ns/1ps
module tb;
    reg [15:0] a = 0; reg [2:0] d = 0; reg rw = 1, phi2 = 0, nphi0 = 1, nreset = 0, ninh = 1;
    reg [2:0] mode = 0; reg [1:0] sid2_adr = 0;
    wire ram_ce_n, ram_oe_n, ram_we_n, rom_ce_n, rom_oe_n, rom_we_n;
    wire [18:16] ram_a; wire [18:14] rom_a;
    wire cia1, cia2, via1, via2, acia, sid1, sid2; wire [3:0] exp_n;

    bitfang65_cpld dut(.a(a), .d(d), .rw(rw), .phi2(phi2), .nphi0(nphi0), .nreset(nreset), .ninh(ninh),
        .mode(mode), .sid2_adr(sid2_adr), .ram_ce_n(ram_ce_n), .ram_oe_n(ram_oe_n), .ram_we_n(ram_we_n),
        .ram_a(ram_a), .rom_ce_n(rom_ce_n), .rom_oe_n(rom_oe_n), .rom_we_n(rom_we_n), .rom_a(rom_a),
        .cs_cia1_n(cia1), .cs_cia2_n(cia2), .cs_via1_n(via1), .cs_via2_n(via2), .cs_acia_n(acia),
        .cs_sid1_n(sid1), .cs_sid2_n(sid2), .exp_n(exp_n));

    integer errors = 0, checks = 0;

    // Ausgewählter Baustein als Text: "RAM2", "ROM7", "CIA1", ..., "-" (keiner), "!!" (mehrere)
    function [8*6:1] who;
        input dummy;
        integer n;
        begin
            n = !ram_ce_n + !rom_ce_n + !cia1 + !cia2 + !via1 + !via2 + !acia + !sid1 + !sid2
              + !exp_n[0] + !exp_n[1] + !exp_n[2] + !exp_n[3];
            if (n > 1) who = "!!";
            else if (!ram_ce_n) who = {"RAM", 8'(8'd48 + ram_a)};
            else if (!rom_ce_n) who = (rom_a >= 10) ? {"ROM", 8'(8'd48 + rom_a / 10), 8'(8'd48 + rom_a % 10)}
                                                    : {"ROM", 8'(8'd48 + rom_a)};
            else if (!cia1) who = "CIA1"; else if (!cia2) who = "CIA2";
            else if (!via1) who = "VIA1"; else if (!via2) who = "VIA2";
            else if (!acia) who = "ACIA"; else if (!sid1) who = "SID1"; else if (!sid2) who = "SID2";
            else if (!exp_n[0]) who = "EXP0"; else if (!exp_n[1]) who = "EXP1";
            else if (!exp_n[2]) who = "EXP2"; else if (!exp_n[3]) who = "EXP3";
            else who = "-";
        end
    endfunction

    // Ein Buszyklus: PHI1 Adresse anlegen, PHI2 prüfen, Ende PHI2 übernimmt der CPLD
    task cyc(input [15:0] adr, input r, input [2:0] dat, input [8*6:1] soll);
        reg [8*6:1] got;
        begin
            a = adr; rw = r; d = dat; #30;
            nphi0 = 0; #10; phi2 = 1; #40;
            got = who(0); checks = checks + 1;
            if (got != soll) begin
                errors = errors + 1;
                $display("FEHLER Modus %0d %s $%h: erwartet %0s, bekommen %0s", mode, r ? "lesen " : "schreib", adr, soll, got);
            end
            if (!r && !ram_ce_n && ram_we_n) begin errors = errors + 1; $display("FEHLER: RAM-/WE fehlt bei $%h", adr); end
            #30; nphi0 = 1; #10;
            if (!ram_we_n || !rom_we_n) begin errors = errors + 1; $display("FEHLER: /WE nach PHI0-Ende"); end
            phi2 = 0; #40;
        end
    endtask
    task R(input [15:0] adr, input [8*6:1] e); cyc(adr, 1, 0, e); endtask
    task W(input [15:0] adr, input [2:0] dat, input [8*6:1] e); cyc(adr, 0, dat, e); endtask
    task reset_mode(input [2:0] m); begin mode = m; nreset = 0; #50; nreset = 1; #50; end endtask

    initial begin
        // ---------------- eigener Modus
        reset_mode(0);
        R(16'h1234, "RAM0"); R(16'h9000, "RAM4"); R(16'hE000, "ROM3"); W(16'hE000, 0, "RAM0");
        R(16'hC000, "-");    R(16'hC010, "VIA1"); R(16'hC020, "VIA2"); R(16'hC033, "ACIA");
        R(16'hC04F, "CIA1"); R(16'hC050, "CIA2"); R(16'hC065, "SID1"); R(16'hC09F, "SID2");
        R(16'hC0A0, "EXP0"); R(16'hC0C0, "EXP1"); R(16'hC200, "EXP2"); R(16'hC900, "EXP3");
        W(16'hC0D0, 3'b100, "-"); R(16'h9000, "RAM6");                 // RAM-Bank 2 → physisch 6
        W(16'hC0E5, 0, "-");      W(16'hC0D0, 3'b001, "-");            // Flashseite 5, Fenster an
        R(16'h8000, "ROM5"); W(16'hBFFF, 0, "-");                      // ohne Freigabe kein Schreiben
        W(16'hC0D8, 3'b001, "-"); W(16'hBFFF, 0, "ROM5");              // Schreibfreigabe
        W(16'hC0DF, 0, "-");      W(16'hBFFF, 0, "-");  R(16'hA000, "ROM5");
        W(16'hC0D0, 0, "-");      R(16'h8000, "RAM4");
        ninh = 0; R(16'h1234, "-"); W(16'h1234, 0, "RAM0"); R(16'hC010, "-"); ninh = 1;

        // ---------------- Apple IIe
        reset_mode(1);
        R(16'h0300, "RAM0"); W(16'hC003, 0, "-"); R(16'h0300, "RAM1"); W(16'h0300, 0, "RAM0");
        W(16'hC005, 0, "-"); W(16'h0300, 0, "RAM1");
        W(16'hC001, 0, "-"); R(16'h0400, "RAM0"); R(16'hC055, "-"); R(16'h0400, "RAM1");
        R(16'h2000, "RAM1"); R(16'hC054, "-"); R(16'hC057, "-"); R(16'h2000, "RAM0"); R(16'h4000, "RAM1");
        W(16'hC000, 0, "-"); W(16'hC002, 0, "-"); W(16'hC004, 0, "-");
        // Language Card: nach Reset ROM lesen, RAM Bank 2 schreiben
        R(16'hD000, "ROM7"); W(16'hD000, 0, "RAM0");
        R(16'hC08B, "-"); R(16'hC08B, "-"); R(16'hD000, "RAM2"); R(16'hE000, "RAM0"); W(16'hD000, 0, "RAM2");
        R(16'hC080, "-"); W(16'hD000, 0, "-"); R(16'hD000, "RAM0");
        R(16'hC081, "-"); W(16'hD000, 0, "-"); R(16'hD000, "ROM7");
        R(16'hC081, "-"); W(16'hD000, 0, "RAM0");
        W(16'hC081, 0, "-"); R(16'hC083, "-"); W(16'hD000, 0, "RAM0");   // Schreiben setzt Vorstufe zurück, WE bleibt
        R(16'hC080, "-"); R(16'hC083, "-"); W(16'hD000, 0, "-");          // nur ein Lesezugriff: noch kein WE
        W(16'hC009, 0, "-"); R(16'h0100, "RAM1"); R(16'h0200, "RAM0"); W(16'hC008, 0, "-");
        // Slot-ROMs und interner ROM
        R(16'hC600, "ROM6"); W(16'hC007, 0, "-"); R(16'hC600, "ROM7"); R(16'hC400, "ROM7"); W(16'hC006, 0, "-");
        R(16'hC400, "VIA2"); R(16'hC0A8, "ACIA"); R(16'hC0A0, "-"); R(16'hC0D3, "EXP0"); R(16'hC0F1, "EXP1");
        R(16'hC800, "ROM6"); R(16'hC300, "ROM7"); R(16'hC800, "ROM7"); R(16'hCFFF, "ROM7"); R(16'hC800, "ROM6");
        W(16'hC00B, 0, "-"); R(16'hC300, "ROM6");
        ninh = 0; R(16'hC400, "-"); ninh = 1;

        // ---------------- C64
        reset_mode(2);
        R(16'h0800, "RAM0"); R(16'hA000, "ROM10"); W(16'hA000, 0, "RAM0"); R(16'hE000, "ROM11");
        R(16'hD000, "-");    R(16'hD400, "SID1");  R(16'hD420, "SID2");    R(16'hD440, "SID1");
        R(16'hD800, "RAM2"); W(16'hDBFF, 0, "RAM2"); R(16'hDC0D, "CIA1"); R(16'hDD00, "CIA2");
        R(16'hDE00, "ACIA"); R(16'hDE80, "EXP0"); R(16'hDF00, "EXP1"); R(16'hC000, "RAM0");
        W(16'h0000, 3'b111, "RAM0"); W(16'h0001, 3'b000, "RAM0");        // alles RAM
        R(16'hA000, "RAM0"); R(16'hD000, "RAM0"); R(16'hE000, "RAM0");
        W(16'h0001, 3'b001, "RAM0"); R(16'hA000, "RAM0"); R(16'hD000, "ROM11"); W(16'hD000, 0, "RAM0");
        W(16'h0001, 3'b101, "RAM0"); R(16'hDC00, "CIA1");
        W(16'h0001, 3'b110, "RAM0"); R(16'hA000, "RAM0"); R(16'hE000, "ROM11"); R(16'hDC00, "CIA1");
        W(16'h0000, 3'b000, "RAM0"); R(16'hA000, "ROM10");               // DDR Eingang: wieder Standard
        sid2_adr = 1; R(16'hD420, "SID1"); R(16'hD500, "SID2"); R(16'hD520, "SID1");
        sid2_adr = 2; R(16'hDE00, "SID2"); R(16'hDE40, "-"); R(16'hD420, "SID1");
        sid2_adr = 3; R(16'hD420, "SID1"); R(16'hDE00, "ACIA");

        // ---------------- PET, VIC-20 (vorläufig)
        reset_mode(3); R(16'h8000, "RAM0"); R(16'hC000, "ROM15"); R(16'hE810, "-"); W(16'hC000, 0, "-");
        reset_mode(4); R(16'h9000, "-"); R(16'h8000, "ROM18"); R(16'hA000, "RAM0"); R(16'hE000, "ROM19");

        $display("%0d Prüfungen, %0d Fehler", checks, errors);
        $finish;
    end
endmodule
