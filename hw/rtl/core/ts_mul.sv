// ts_mul: two-stage pipelined 32x32 multiplier for the M extension.
//
// Stage 1 (EX) extends both operands to 33 bits according to the
// operation, splits each into a signed 17-bit high half and an unsigned
// 16-bit low half, and registers the four partial products. Stage 2
// (MEM) adds them and selects the low or high word.
//
//   a = ah * 2^16 + al        b = bh * 2^16 + bl
//   a * b = ah*bh * 2^32 + (ah*bl + al*bh) * 2^16 + al*bl
//
// Every partial product is a 17x17 signed multiply (the low halves are
// zero-extended), so stage 1 maps onto four DSP-sized multipliers.
//
// The result for operands presented in cycle n is on result_o in cycle
// n+1. There is no valid or enable: the stage registers load every
// cycle and the pipeline only looks at result_o for a multiply in MEM.

module ts_mul
  import ts_pkg::*;
(
  input  logic        clk_i,

  // Stage 1
  input  mul_op_e     op_i,
  input  logic [31:0] a_i,
  input  logic [31:0] b_i,

  // Stage 2
  output logic [31:0] result_o
);

  // MULH and MULHSU treat rs1 as signed, MULH treats rs2 as signed. For
  // MUL the low word is the same either way.
  logic        a_signed;
  logic        b_signed;
  logic [32:0] a_ext;
  logic [32:0] b_ext;

  assign a_signed = (op_i == MUL_HSS) || (op_i == MUL_HSU);
  assign b_signed = (op_i == MUL_HSS);
  assign a_ext    = {a_signed & a_i[31], a_i};
  assign b_ext    = {b_signed & b_i[31], b_i};

  logic signed [16:0] ah, bh, al, bl;

  assign ah = $signed(a_ext[32:16]);
  assign bh = $signed(b_ext[32:16]);
  assign al = $signed({1'b0, a_ext[15:0]});
  assign bl = $signed({1'b0, b_ext[15:0]});

  logic signed [33:0] pp_hh_q, pp_hl_q, pp_lh_q, pp_ll_q;
  mul_op_e            op_q;

  always_ff @(posedge clk_i) begin
    pp_hh_q <= ah * bh;
    pp_hl_q <= ah * bl;
    pp_lh_q <= al * bh;
    pp_ll_q <= al * bl;
    op_q    <= op_i;
  end

  // Stage 2. A 33x33 signed product needs 66 bits, but only the low 64
  // are ever selected and they are exact modulo 2^64.
  logic [63:0] prod;

  assign prod = (64'(pp_hh_q) << 32) +
                ((64'(pp_hl_q) + 64'(pp_lh_q)) << 16) +
                64'(pp_ll_q);

  assign result_o = (op_q == MUL_LO) ? prod[31:0] : prod[63:32];

endmodule
