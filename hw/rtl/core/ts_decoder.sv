// ts_decoder: RV32I + Zicsr + Zifencei instruction decoder.
//
// Produces the ctrl_t control word for one instruction. The decoder is
// strict: any encoding not defined by the supported extensions,
// including reserved funct3/funct7 values, sets ctrl.illegal. Fields of
// an illegal instruction other than ctrl.illegal are don't-care for
// consumers but are driven to the inert defaults below, so an illegal
// instruction never writes a register or touches memory.
//
// The M extension is decoded in full: MUL* set ctrl.mul, DIV/DIVU/REM/
// REMU set ctrl.div.

module ts_decoder
  import ts_pkg::*;
(
  input  logic [31:0] inst_i,
  output ctrl_t       ctrl_o
);

  logic [6:0] opcode;
  logic [2:0] funct3;
  logic [6:0] funct7;
  logic [4:0] rd;
  logic [4:0] rs1;
  logic [4:0] rs2;

  assign opcode = inst_i[6:0];
  assign rd     = inst_i[11:7];
  assign funct3 = inst_i[14:12];
  assign rs1    = inst_i[19:15];
  assign rs2    = inst_i[24:20];
  assign funct7 = inst_i[31:25];

  imm_type_e   imm_type;
  logic [31:0] imm;
  logic        writes_rd;

  ts_immgen u_immgen (
    .inst_i (inst_i),
    .type_i (imm_type),
    .imm_o  (imm)
  );

  always_comb begin
    ctrl_o          = '0;
    ctrl_o.rs1      = rs1;
    ctrl_o.rs2      = rs2;
    ctrl_o.rd       = rd;
    ctrl_o.alu_op   = ALU_ADD;
    ctrl_o.opa_sel  = OPA_RS1;
    ctrl_o.opb_sel  = OPB_IMM;
    ctrl_o.wb_sel   = WB_ALU;
    ctrl_o.br_op    = funct3;
    ctrl_o.mem_size = funct3;
    ctrl_o.mul_op   = mul_op_e'(funct3[1:0]);
    ctrl_o.div_op   = div_op_e'(funct3[1:0]);
    ctrl_o.csr_op   = csr_op_e'(funct3[1:0]);
    ctrl_o.csr_addr = inst_i[31:20];

    imm_type  = IMM_I;
    writes_rd = 1'b0;

    unique case (opcode)
      OPC_LUI: begin
        imm_type       = IMM_U;
        ctrl_o.opa_sel = OPA_ZERO;
        writes_rd      = 1'b1;
      end

      OPC_AUIPC: begin
        imm_type       = IMM_U;
        ctrl_o.opa_sel = OPA_PC;
        writes_rd      = 1'b1;
      end

      OPC_JAL: begin
        // ALU computes the target, PC + imm; rd receives PC + 4.
        imm_type       = IMM_J;
        ctrl_o.opa_sel = OPA_PC;
        ctrl_o.wb_sel  = WB_PC4;
        ctrl_o.jal     = 1'b1;
        writes_rd      = 1'b1;
      end

      OPC_JALR: begin
        if (funct3 == 3'b000) begin
          ctrl_o.rs1_re = 1'b1;
          ctrl_o.wb_sel = WB_PC4;
          ctrl_o.jalr   = 1'b1;
          writes_rd     = 1'b1;
        end else begin
          ctrl_o.illegal = 1'b1;
        end
      end

      OPC_BRANCH: begin
        imm_type       = IMM_B;
        ctrl_o.opa_sel = OPA_PC;
        unique case (funct3)
          F3_BEQ, F3_BNE, F3_BLT, F3_BGE, F3_BLTU, F3_BGEU: begin
            ctrl_o.rs1_re = 1'b1;
            ctrl_o.rs2_re = 1'b1;
            ctrl_o.branch = 1'b1;
          end
          default: ctrl_o.illegal = 1'b1;
        endcase
      end

      OPC_LOAD: begin
        unique case (funct3)
          F3_B, F3_H, F3_W, F3_BU, F3_HU: begin
            ctrl_o.rs1_re = 1'b1;
            ctrl_o.mem_re = 1'b1;
            ctrl_o.wb_sel = WB_MEM;
            writes_rd     = 1'b1;
          end
          default: ctrl_o.illegal = 1'b1;
        endcase
      end

      OPC_STORE: begin
        imm_type = IMM_S;
        unique case (funct3)
          F3_B, F3_H, F3_W: begin
            ctrl_o.rs1_re = 1'b1;
            ctrl_o.rs2_re = 1'b1;
            ctrl_o.mem_we = 1'b1;
          end
          default: ctrl_o.illegal = 1'b1;
        endcase
      end

      OPC_OP_IMM: begin
        ctrl_o.rs1_re = 1'b1;
        writes_rd     = 1'b1;
        unique case (funct3)
          3'b000: ctrl_o.alu_op = ALU_ADD;
          3'b010: ctrl_o.alu_op = ALU_SLT;
          3'b011: ctrl_o.alu_op = ALU_SLTU;
          3'b100: ctrl_o.alu_op = ALU_XOR;
          3'b110: ctrl_o.alu_op = ALU_OR;
          3'b111: ctrl_o.alu_op = ALU_AND;
          3'b001: begin
            ctrl_o.alu_op  = ALU_SLL;
            ctrl_o.illegal = (funct7 != 7'b0000000);
          end
          3'b101: begin
            ctrl_o.alu_op  = funct7[5] ? ALU_SRA : ALU_SRL;
            ctrl_o.illegal = (funct7 != 7'b0000000) && (funct7 != 7'b0100000);
          end
          default: ;
        endcase
      end

      OPC_OP: begin
        ctrl_o.rs1_re  = 1'b1;
        ctrl_o.rs2_re  = 1'b1;
        ctrl_o.opb_sel = OPB_RS2;
        writes_rd      = 1'b1;
        unique case ({funct7, funct3})
          {7'b0000000, 3'b000}: ctrl_o.alu_op = ALU_ADD;
          {7'b0100000, 3'b000}: ctrl_o.alu_op = ALU_SUB;
          {7'b0000000, 3'b001}: ctrl_o.alu_op = ALU_SLL;
          {7'b0000000, 3'b010}: ctrl_o.alu_op = ALU_SLT;
          {7'b0000000, 3'b011}: ctrl_o.alu_op = ALU_SLTU;
          {7'b0000000, 3'b100}: ctrl_o.alu_op = ALU_XOR;
          {7'b0000000, 3'b101}: ctrl_o.alu_op = ALU_SRL;
          {7'b0100000, 3'b101}: ctrl_o.alu_op = ALU_SRA;
          {7'b0000000, 3'b110}: ctrl_o.alu_op = ALU_OR;
          {7'b0000000, 3'b111}: ctrl_o.alu_op = ALU_AND;
          {7'b0000001, 3'b000},
          {7'b0000001, 3'b001},
          {7'b0000001, 3'b010},
          {7'b0000001, 3'b011}: ctrl_o.mul    = 1'b1;
          {7'b0000001, 3'b100},
          {7'b0000001, 3'b101},
          {7'b0000001, 3'b110},
          {7'b0000001, 3'b111}: ctrl_o.div    = 1'b1;
          default:              ctrl_o.illegal = 1'b1;
        endcase
      end

      OPC_MISC_MEM: begin
        // FENCE ignores its fm/pred/succ/rs1/rd fields, as permitted by
        // the specification; the core is single-hart and in-order.
        unique case (funct3)
          3'b000:  ctrl_o.fence   = 1'b1;
          3'b001:  ctrl_o.fence_i = 1'b1;
          default: ctrl_o.illegal = 1'b1;
        endcase
      end

      OPC_SYSTEM: begin
        if (funct3 == 3'b000) begin
          unique case (inst_i)
            INST_ECALL:  ctrl_o.ecall  = 1'b1;
            INST_EBREAK: ctrl_o.ebreak = 1'b1;
            INST_MRET:   ctrl_o.mret   = 1'b1;
            INST_WFI:    ctrl_o.wfi    = 1'b1;
            default:     ctrl_o.illegal = 1'b1;
          endcase
        end else if (funct3 == 3'b100) begin
          ctrl_o.illegal = 1'b1;
        end else begin
          // Zicsr. funct3[2] selects the immediate form.
          ctrl_o.csr    = 1'b1;
          ctrl_o.wb_sel = WB_CSR;
          ctrl_o.rs1_re = ~funct3[2];
          writes_rd     = 1'b1;
          if (funct3[2]) imm_type = IMM_Z;
          ctrl_o.csr_re = (funct3[1:0] != CSR_RW) || (rd != 5'd0);
          ctrl_o.csr_we = (funct3[1:0] == CSR_RW) || (rs1 != 5'd0);
        end
      end

      default: ctrl_o.illegal = 1'b1;
    endcase

    ctrl_o.imm   = imm;
    ctrl_o.rd_we = writes_rd && !ctrl_o.illegal && (rd != 5'd0);

    // An illegal instruction must have no architectural side effects.
    if (ctrl_o.illegal) begin
      ctrl_o.rs1_re  = 1'b0;
      ctrl_o.rs2_re  = 1'b0;
      ctrl_o.branch  = 1'b0;
      ctrl_o.jal     = 1'b0;
      ctrl_o.jalr    = 1'b0;
      ctrl_o.mem_re  = 1'b0;
      ctrl_o.mem_we  = 1'b0;
      ctrl_o.mul     = 1'b0;
      ctrl_o.div     = 1'b0;
      ctrl_o.csr     = 1'b0;
      ctrl_o.csr_re  = 1'b0;
      ctrl_o.csr_we  = 1'b0;
      ctrl_o.fence   = 1'b0;
      ctrl_o.fence_i = 1'b0;
      ctrl_o.ecall   = 1'b0;
      ctrl_o.ebreak  = 1'b0;
      ctrl_o.mret    = 1'b0;
      ctrl_o.wfi     = 1'b0;
    end
  end

endmodule
