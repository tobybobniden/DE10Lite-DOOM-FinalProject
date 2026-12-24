// sim_inputs.v - KEY/SW driver for the L3 SoC simulation.
//
// Reads a schedule file: one line per change, "<sys_cycle> <keys_hex> <sw_hex>"
//   keys = KEY1,KEY0 pin levels (0 = pressed, reset 3); sw = SW9..SW0 pin levels (1 = up, reset 0).
// The file name comes from +input_file=<path> or, if absent, the FILE parameter (hw/soc.py passes env
// DE10_SIM_INPUT_FILE at build time).  A missing file means no changes.  Entries must be sorted by cycle.
`timescale 1ns/1ps
module sim_inputs #(
    parameter FILE = ""
) (
    input  wire        clk,
    output reg  [1:0]  keys,
    output reg  [9:0]  sw
);
    localparam integer MAXSCHED = 512;
    reg [31:0] s_cycle [0:MAXSCHED-1];
    reg [1:0]  s_keys  [0:MAXSCHED-1];
    reg [9:0]  s_sw    [0:MAXSCHED-1];
    integer n, idx, fd, rc, have;
    integer c32, k, s;
    reg [31:0] cycle;
    reg [1023:0] fname;

    initial begin
        keys = 2'b11; sw = 10'd0;
        n = 0; idx = 0; cycle = 0;
        have = $value$plusargs("input_file=%s", fname);
        if (!have && FILE != "") begin fname = FILE; have = 2; end
        if (have != 0) begin
            fd = $fopen(fname, "r");
            if (fd == 0) begin
                $display("sim_inputs: cannot open %0s (no input events)", fname);
            end else begin
                rc = 3;
                while (rc == 3 && n < MAXSCHED) begin
                    rc = $fscanf(fd, "%d %h %h\n", c32, k, s);
                    if (rc == 3) begin
                        s_cycle[n] = c32[31:0]; s_keys[n] = k[1:0]; s_sw[n] = s[9:0];
                        n = n + 1;
                    end
                end
                $fclose(fd);
                $display("sim_inputs: loaded %0d entries from %0s", n, fname);
            end
        end
    end

    always @(posedge clk) begin
        cycle <= cycle + 32'd1;
        if (idx < n && cycle >= s_cycle[idx]) begin
            keys <= s_keys[idx];
            sw   <= s_sw[idx];
            idx  <= idx + 1;
        end
    end
endmodule
