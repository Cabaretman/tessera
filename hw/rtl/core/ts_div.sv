// ts_div: iterative radix-2 divider for DIV, DIVU, REM and REMU.
//
// start_i samples the operands and operation. The divider then runs one
// restoring step per cycle on the operand magnitudes, WIDTH steps in
// all, and holds done_o high with the result until the cycle after,
// when it is free again. With WIDTH = 32 a divide occupies the unit for
// 34 cycles counting the start cycle; the pipeline stalls EX for 33.
//
// The two special cases defined by the M extension finish in the cycle
// after start_i:
//
//   divide by zero      quotient all ones, remainder the dividend
//   signed overflow     (most negative) / -1: quotient the dividend,
//                       remainder zero
//
// kill_i abandons a divide in progress, for a pipeline flush; the unit
// is free in the next cycle. It wins over start_i.
//
// WIDTH is a parameter only so that the unit testbench can check every
// operand pair at a small width; the core uses 32.

module ts_div
  import ts_pkg::*;
#(
  parameter int unsigned WIDTH = 32
) (
  input  logic             clk_i,
  input  logic             rst_ni,

  input  logic             start_i,  // ignored while busy
  input  logic             kill_i,
  input  div_op_e          op_i,
  input  logic [WIDTH-1:0] a_i,
  input  logic [WIDTH-1:0] b_i,

  output logic             busy_o,
  output logic             done_o,
  output logic [WIDTH-1:0] result_o
);

  localparam int unsigned CW = $clog2(WIDTH + 1);
  localparam logic [CW-1:0] STEPS = CW'(WIDTH);

  logic             busy_q;
  logic [CW-1:0]    count_q;
  logic [WIDTH-1:0] quot_q;     // dividend shifting out, quotient in
  logic [WIDTH-1:0] rem_q;
  logic [WIDTH-1:0] divisor_q;
  logic             neg_quot_q;
  logic             neg_rem_q;
  logic             want_rem_q;

  // Operand set-up for start_i.
  logic             is_signed;
  logic             a_neg, b_neg;
  logic [WIDTH-1:0] a_mag, b_mag;
  logic             by_zero, overflow;

  assign is_signed = (op_i == DIV_DIV) || (op_i == DIV_REM);
  assign a_neg     = is_signed && a_i[WIDTH-1];
  assign b_neg     = is_signed && b_i[WIDTH-1];
  assign a_mag     = a_neg ? -a_i : a_i;
  assign b_mag     = b_neg ? -b_i : b_i;
  assign by_zero   = (b_i == '0);
  assign overflow  = is_signed && (a_i == {1'b1, {(WIDTH-1){1'b0}}}) &&
                     (b_i == '1);

  // One restoring step: shift the next dividend bit into the partial
  // remainder and subtract the divisor if it fits.
  logic [WIDTH:0]   shifted;
  logic [WIDTH:0]   diff;
  logic             fits;

  assign shifted = {rem_q, quot_q[WIDTH-1]};
  assign diff    = shifted - {1'b0, divisor_q};
  assign fits    = !diff[WIDTH];

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      busy_q     <= 1'b0;
      count_q    <= '0;
      quot_q     <= '0;
      rem_q      <= '0;
      divisor_q  <= '0;
      neg_quot_q <= 1'b0;
      neg_rem_q  <= 1'b0;
      want_rem_q <= 1'b0;
    end else if (kill_i) begin
      busy_q <= 1'b0;
    end else if (!busy_q) begin
      if (start_i) begin
        busy_q     <= 1'b1;
        want_rem_q <= (op_i == DIV_REM) || (op_i == DIV_REMU);
        divisor_q  <= b_mag;
        if (by_zero || overflow) begin
          // Load the final values and skip the iterations.
          count_q    <= STEPS;
          quot_q     <= by_zero ? '1 : a_i;
          rem_q      <= by_zero ? a_i : '0;
          neg_quot_q <= 1'b0;
          neg_rem_q  <= 1'b0;
        end else begin
          count_q    <= '0;
          quot_q     <= a_mag;
          rem_q      <= '0;
          // The quotient is negative when the signs differ; the
          // remainder takes the sign of the dividend.
          neg_quot_q <= a_neg ^ b_neg;
          neg_rem_q  <= a_neg;
        end
      end
    end else if (count_q != STEPS) begin
      count_q <= count_q + 1'b1;
      quot_q  <= {quot_q[WIDTH-2:0], fits};
      rem_q   <= fits ? diff[WIDTH-1:0] : shifted[WIDTH-1:0];
    end else begin
      busy_q <= 1'b0;  // result taken this cycle
    end
  end

  logic [WIDTH-1:0] quot;
  logic [WIDTH-1:0] rem;

  assign quot = neg_quot_q ? -quot_q : quot_q;
  assign rem  = neg_rem_q  ? -rem_q  : rem_q;

  assign busy_o   = busy_q;
  assign done_o   = busy_q && (count_q == STEPS);
  assign result_o = want_rem_q ? rem : quot;

endmodule
