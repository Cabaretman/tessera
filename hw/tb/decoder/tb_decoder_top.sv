// Testbench wrapper: exposes ts_decoder's packed control word as flat
// ports so the C++ testbench does not depend on struct bit layout.

module tb_decoder_top
  import ts_pkg::*;
(
  input  logic [31:0] inst_i,

  output logic        illegal_o,
  output logic [4:0]  rs1_o,
  output logic [4:0]  rs2_o,
  output logic [4:0]  rd_o,
  output logic        rs1_re_o,
  output logic        rs2_re_o,
  output logic        rd_we_o,
  output logic [3:0]  alu_op_o,
  output logic [1:0]  opa_sel_o,
  output logic        opb_sel_o,
  output logic [31:0] imm_o,
  output logic [1:0]  wb_sel_o,
  output logic        branch_o,
  output logic [2:0]  br_op_o,
  output logic        jal_o,
  output logic        jalr_o,
  output logic        mem_re_o,
  output logic        mem_we_o,
  output logic [2:0]  mem_size_o,
  output logic        mul_o,
  output logic [1:0]  mul_op_o,
  output logic        div_o,
  output logic [1:0]  div_op_o,
  output logic        csr_o,
  output logic [1:0]  csr_op_o,
  output logic [11:0] csr_addr_o,
  output logic        csr_re_o,
  output logic        csr_we_o,
  output logic        fence_o,
  output logic        fence_i_o,
  output logic        ecall_o,
  output logic        ebreak_o,
  output logic        mret_o,
  output logic        wfi_o
);

  ctrl_t c;

  ts_decoder u_dut (
    .inst_i (inst_i),
    .ctrl_o (c)
  );

  assign illegal_o  = c.illegal;
  assign rs1_o      = c.rs1;
  assign rs2_o      = c.rs2;
  assign rd_o       = c.rd;
  assign rs1_re_o   = c.rs1_re;
  assign rs2_re_o   = c.rs2_re;
  assign rd_we_o    = c.rd_we;
  assign alu_op_o   = c.alu_op;
  assign opa_sel_o  = c.opa_sel;
  assign opb_sel_o  = c.opb_sel;
  assign imm_o      = c.imm;
  assign wb_sel_o   = c.wb_sel;
  assign branch_o   = c.branch;
  assign br_op_o    = c.br_op;
  assign jal_o      = c.jal;
  assign jalr_o     = c.jalr;
  assign mem_re_o   = c.mem_re;
  assign mem_we_o   = c.mem_we;
  assign mem_size_o = c.mem_size;
  assign mul_o      = c.mul;
  assign mul_op_o   = c.mul_op;
  assign div_o      = c.div;
  assign div_op_o   = c.div_op;
  assign csr_o      = c.csr;
  assign csr_op_o   = c.csr_op;
  assign csr_addr_o = c.csr_addr;
  assign csr_re_o   = c.csr_re;
  assign csr_we_o   = c.csr_we;
  assign fence_o    = c.fence;
  assign fence_i_o  = c.fence_i;
  assign ecall_o    = c.ecall;
  assign ebreak_o   = c.ebreak;
  assign mret_o     = c.mret;
  assign wfi_o      = c.wfi;

endmodule
