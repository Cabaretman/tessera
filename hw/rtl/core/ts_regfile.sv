// ts_regfile: integer register file, two read ports, one write port.
//
// x0 reads as zero and ignores writes. Reads are combinational; the
// write is clocked. With BYPASS set, a read of the register being
// written in the same cycle returns the write data, which lets WB and
// ID overlap in the pipeline without a separate forwarding path.
//
// The array has no reset. Software is expected to initialise every
// register it reads, as on real hardware.

module ts_regfile #(
  parameter bit BYPASS = 1'b1
) (
  input  logic        clk_i,

  input  logic [4:0]  raddr_a_i,
  output logic [31:0] rdata_a_o,
  input  logic [4:0]  raddr_b_i,
  output logic [31:0] rdata_b_o,

  input  logic        we_i,
  input  logic [4:0]  waddr_i,
  input  logic [31:0] wdata_i
);

  // Readable from testbenches without a debug port.
  logic [31:0] regs [32] /* verilator public_flat_rd */;
  logic        wr_en;

  assign wr_en = we_i && (waddr_i != 5'd0);

  always_ff @(posedge clk_i) begin
    if (wr_en) regs[waddr_i] <= wdata_i;
  end

  always_comb begin
    if (raddr_a_i == 5'd0)
      rdata_a_o = '0;
    else if (BYPASS && wr_en && (waddr_i == raddr_a_i))
      rdata_a_o = wdata_i;
    else
      rdata_a_o = regs[raddr_a_i];

    if (raddr_b_i == 5'd0)
      rdata_b_o = '0;
    else if (BYPASS && wr_en && (waddr_i == raddr_b_i))
      rdata_b_o = wdata_i;
    else
      rdata_b_o = regs[raddr_b_i];
  end

endmodule
