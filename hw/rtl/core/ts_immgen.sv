// ts_immgen: immediate extraction for all RV32 instruction formats.
//
// Every format except IMM_Z sign-extends from inst[31], so the sign bit
// is a single wire in hardware regardless of format.

module ts_immgen
  import ts_pkg::*;
(
  /* verilator lint_off UNUSEDSIGNAL */
  input  logic [31:0] inst_i,  // inst[6:0] is the opcode, not used here
  /* verilator lint_on UNUSEDSIGNAL */
  input  imm_type_e   type_i,
  output logic [31:0] imm_o
);

  logic s;

  assign s = inst_i[31];

  always_comb begin
    unique case (type_i)
      IMM_I:   imm_o = {{21{s}}, inst_i[30:20]};
      IMM_S:   imm_o = {{21{s}}, inst_i[30:25], inst_i[11:7]};
      IMM_B:   imm_o = {{20{s}}, inst_i[7], inst_i[30:25], inst_i[11:8], 1'b0};
      IMM_U:   imm_o = {inst_i[31:12], 12'd0};
      IMM_J:   imm_o = {{12{s}}, inst_i[19:12], inst_i[20], inst_i[30:21], 1'b0};
      IMM_Z:   imm_o = {27'd0, inst_i[19:15]};
      default: imm_o = '0;
    endcase
  end

endmodule
