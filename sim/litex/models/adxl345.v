// adxl345.v - behavioral model of the ADXL345 accelerometer as a 4-wire SPI slave (mode 3: CPOL=1, CPHA=1).
//
// Simulation only (not synthesizable).  Pins follow the DE10-Lite golden top:
//   cs_n = GSENSOR_CS_N, sclk = GSENSOR_SCLK, sdi = GSENSOR_SDI (master out), sdo = GSENSOR_SDO (master in).
// Protocol: byte 0 = {R/W, MB, addr[5:0]}; R/W=1 read; MB=1 auto-increment multi-byte.  The slave shifts SDO
// out on SCLK falling edges and samples SDI on rising edges; SDO is high-Z while cs_n is high.
// Registers: DEVID 0x00 = 0xE5; BW_RATE 0x2C, POWER_CTL 0x2D, DATA_FORMAT 0x31 read/write storage;
// DATAX0..DATAZ1 0x32..0x37 = 16-bit little-endian two's complement (256 LSB/g), reading 0 until
// POWER_CTL.Measure (bit 3) is set.  3-wire mode (DATA_FORMAT.SPI) is not modelled.
//
// Tilt values (signed LSB) can be set:
//   +adxl_x=<n> +adxl_y=<n> +adxl_z=<n>    initial values (defaults 0, 0, 256)
//   +adxl_file=<path>                      lines "<cycle> <x> <y> <z>" (decimal, cycles non-decreasing,
//                                          '#' or blank lines are not allowed: keep the file plain numbers);
//                                          at clk cycle >= <cycle> the new values take effect.
// New values are applied only while cs_n is high, so a transaction never sees a torn sample.
// `clk` is only used to count cycles for the schedule; it may be tied to sys_clk.
`timescale 1ns/1ps

module adxl345 #(
    parameter FILE = ""   // default schedule file when +adxl_file is absent (SoC sim build); missing file = no schedule
) (
    input  wire clk,
    input  wire cs_n,
    input  wire sclk,
    input  wire sdi,
    output wire sdo,
    output wire int1,
    output wire int2
);
    localparam integer MAXSCHED = 256;

    // ---- tilt schedule -----------------------------------------------------------------
    reg [63:0] sched_cycle [0:MAXSCHED-1];
    reg signed [31:0] sched_x [0:MAXSCHED-1];
    reg signed [31:0] sched_y [0:MAXSCHED-1];
    reg signed [31:0] sched_z [0:MAXSCHED-1];
    integer nsched;
    integer sidx;
    reg [63:0] cycle;

    reg signed [15:0] pend_x, pend_y, pend_z;     // latest requested values
    reg signed [15:0] x_reg, y_reg, z_reg;        // values visible to SPI reads

    integer fd, rc;
    integer vx, vy, vz;
    integer c32;
    reg [1023:0] fname;
    integer have;

    initial begin
        vx = 0; vy = 0; vz = 256;
        if ($value$plusargs("adxl_x=%d", vx)) ;
        if ($value$plusargs("adxl_y=%d", vy)) ;
        if ($value$plusargs("adxl_z=%d", vz)) ;
        pend_x = vx[15:0]; pend_y = vy[15:0]; pend_z = vz[15:0];
        x_reg = vx[15:0]; y_reg = vy[15:0]; z_reg = vz[15:0];
        nsched = 0; sidx = 0; cycle = 0;
        have = $value$plusargs("adxl_file=%s", fname);
        if (!have && FILE != "") begin fname = FILE; have = 2; end
        if (have != 0) begin
            fd = $fopen(fname, "r");
            if (fd == 0) begin
                $display("adxl345: cannot open %0s", fname);
                if (have == 1) $finish;
            end
            rc = (fd == 0) ? 0 : 4;
            while (rc == 4 && nsched < MAXSCHED) begin
                rc = $fscanf(fd, "%d %d %d %d\n", c32, vx, vy, vz);
                if (rc == 4) begin
                    sched_cycle[nsched] = {32'd0, c32};
                    sched_x[nsched] = vx;
                    sched_y[nsched] = vy;
                    sched_z[nsched] = vz;
                    nsched = nsched + 1;
                end
            end
            if (fd != 0) $fclose(fd);
            $display("adxl345: loaded %0d schedule entries from %0s", nsched, fname);
        end
    end

    always @(posedge clk) begin
        cycle <= cycle + 64'd1;
        if (sidx < nsched && cycle >= sched_cycle[sidx]) begin
            pend_x <= sched_x[sidx][15:0];
            pend_y <= sched_y[sidx][15:0];
            pend_z <= sched_z[sidx][15:0];
            sidx   <= sidx + 1;
        end
        if (cs_n) begin
            x_reg <= pend_x;
            y_reg <= pend_y;
            z_reg <= pend_z;
        end
    end

    // ---- register file -----------------------------------------------------------------
    reg [7:0] r_bw_rate;      // 0x2C
    reg [7:0] r_power_ctl;    // 0x2D
    reg [7:0] r_data_format;  // 0x31

    function [7:0] reg_read;
        input [5:0] a;
        begin
            case (a)
                6'h00: reg_read = 8'hE5;
                6'h2C: reg_read = r_bw_rate;
                6'h2D: reg_read = r_power_ctl;
                6'h31: reg_read = r_data_format;
                6'h32: reg_read = r_power_ctl[3] ? x_reg[7:0]  : 8'h00;
                6'h33: reg_read = r_power_ctl[3] ? x_reg[15:8] : 8'h00;
                6'h34: reg_read = r_power_ctl[3] ? y_reg[7:0]  : 8'h00;
                6'h35: reg_read = r_power_ctl[3] ? y_reg[15:8] : 8'h00;
                6'h36: reg_read = r_power_ctl[3] ? z_reg[7:0]  : 8'h00;
                6'h37: reg_read = r_power_ctl[3] ? z_reg[15:8] : 8'h00;
                default: reg_read = 8'h00;
            endcase
        end
    endfunction

    // ---- SPI slave ---------------------------------------------------------------------
    reg [7:0] nbits;          // SCLK rising edges since CS fell (saturating)
    reg [7:0] rx;
    reg       rd, mb;
    reg [5:0] addr;
    reg [7:0] tx;

    initial begin
        r_bw_rate = 8'h0A; r_power_ctl = 8'h00; r_data_format = 8'h00;
        nbits = 0; rx = 0; rd = 0; mb = 0; addr = 0; tx = 0;
    end

    wire [7:0] rx_next = {rx[6:0], sdi};

    always @(posedge sclk or posedge cs_n) begin
        if (cs_n) begin
            nbits <= 8'd0;
            rx    <= 8'd0;
        end else begin
            rx <= rx_next;
            if (nbits != 8'hFF) nbits <= nbits + 8'd1;
            if (nbits == 8'd7) begin                       // 8th rising edge: command byte complete
                rd   <= rx_next[7];
                mb   <= rx_next[6];
                addr <= rx_next[5:0];
                tx   <= reg_read(rx_next[5:0]);
            end else if (nbits > 8'd7 && nbits[2:0] == 3'd7) begin   // a data byte just completed
                if (!rd) begin
                    case (addr)
                        6'h2C: r_bw_rate     <= rx_next;
                        6'h2D: r_power_ctl   <= rx_next;
                        6'h31: r_data_format <= rx_next;
                        default: ;
                    endcase
                end
                if (mb) begin
                    addr <= addr + 6'd1;
                    tx   <= reg_read(addr + 6'd1);
                end else begin
                    tx   <= 8'h00;
                end
            end
        end
    end

    reg sdo_r;
    always @(negedge sclk or posedge cs_n) begin
        if (cs_n) sdo_r <= 1'b0;
        else if (rd && nbits >= 8'd8) sdo_r <= tx[3'd7 - nbits[2:0]];
        else sdo_r <= 1'b0;
    end

    assign sdo  = cs_n ? 1'bz : sdo_r;
    assign int1 = 1'b0;
    assign int2 = 1'b0;
endmodule
