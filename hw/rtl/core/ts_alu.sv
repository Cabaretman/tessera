// ts_alu: RV32I integer ALU.
//
// Purely combinational. ADD, SUB, SLT and SLTU share one 33-bit adder:
// subtraction is a + ~b + 1, and the carry out of that sum is the
// unsigned a >= b flag. Shift amounts use b[4:0] only, which matches
// both the register and immediate shift encodings (for SRAI the
// immediate carries 0x400 in bits [11:5]).

module ts_alu
  import ts_pkg::*;
(
  input  alu_op_e     op_i,
  input  logic [31:0] a_i,
  input  logic [31:0] b_i,
  output logic [31:0] y_o
);

  logic        sub;
  logic [32:0] sum;
  logic        lt_u;
  logic        lt_s;
  logic [4:0]  shamt;

  assign sub   = (op_i != ALU_ADD);
  assign sum   = {1'b0, a_i} + {1'b0, b_i ^ {32{sub}}} + {32'd0, sub};
  assign lt_u  = ~sum[32];
  assign lt_s  = (a_i[31] != b_i[31]) ? a_i[31] : sum[31];
  assign shamt = b_i[4:0];

  always_comb begin
    unique case (op_i)
      ALU_ADD,
      ALU_SUB:  y_o = sum[31:0];
      ALU_SLL:  y_o = a_i << shamt;
      ALU_SLT:  y_o = {31'd0, lt_s};
      ALU_SLTU: y_o = {31'd0, lt_u};
      ALU_XOR:  y_o = a_i ^ b_i;
      ALU_SRL:  y_o = a_i >> shamt;
      ALU_SRA:  y_o = $unsigned($signed(a_i) >>> shamt);
      ALU_OR:   y_o = a_i | b_i;
      ALU_AND:  y_o = a_i & b_i;
      default:  y_o = '0;
    endcase
  end

endmodule
