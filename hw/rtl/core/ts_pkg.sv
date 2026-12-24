// ts_pkg: architectural constants and shared types for the Tessera core.
//
// Everything that crosses a module boundary inside the core is defined
// here: opcode and funct encodings, ALU operation codes, operand and
// writeback selectors, and the decoded-instruction control word that
// travels down the pipeline.

// Not every consumer uses every constant.
/* verilator lint_off UNUSEDPARAM */
package ts_pkg;

  localparam int unsigned XLEN = 32;

  // ---------------------------------------------------------------------
  // Major opcodes, inst[6:0]. inst[1:0] == 2'b11 for all 32-bit encodings;
  // compressed instructions are not supported.
  // ---------------------------------------------------------------------
  localparam logic [6:0] OPC_LUI      = 7'b0110111;
  localparam logic [6:0] OPC_AUIPC    = 7'b0010111;
  localparam logic [6:0] OPC_JAL      = 7'b1101111;
  localparam logic [6:0] OPC_JALR     = 7'b1100111;
  localparam logic [6:0] OPC_BRANCH   = 7'b1100011;
  localparam logic [6:0] OPC_LOAD     = 7'b0000011;
  localparam logic [6:0] OPC_STORE    = 7'b0100011;
  localparam logic [6:0] OPC_OP_IMM   = 7'b0010011;
  localparam logic [6:0] OPC_OP       = 7'b0110011;
  localparam logic [6:0] OPC_MISC_MEM = 7'b0001111;
  localparam logic [6:0] OPC_SYSTEM   = 7'b1110011;

  // Branch funct3.
  localparam logic [2:0] F3_BEQ  = 3'b000;
  localparam logic [2:0] F3_BNE  = 3'b001;
  localparam logic [2:0] F3_BLT  = 3'b100;
  localparam logic [2:0] F3_BGE  = 3'b101;
  localparam logic [2:0] F3_BLTU = 3'b110;
  localparam logic [2:0] F3_BGEU = 3'b111;

  // Load/store funct3 (mem_size field of the control word).
  localparam logic [2:0] F3_B  = 3'b000;
  localparam logic [2:0] F3_H  = 3'b001;
  localparam logic [2:0] F3_W  = 3'b010;
  localparam logic [2:0] F3_BU = 3'b100;
  localparam logic [2:0] F3_HU = 3'b101;

  // Fixed SYSTEM encodings with funct3 == 0.
  localparam logic [31:0] INST_ECALL  = 32'h0000_0073;
  localparam logic [31:0] INST_EBREAK = 32'h0010_0073;
  localparam logic [31:0] INST_MRET   = 32'h3020_0073;
  localparam logic [31:0] INST_WFI    = 32'h1050_0073;

  // ---------------------------------------------------------------------
  // ALU operations. Values are fixed so that testbenches and the
  // reference model can share them.
  // ---------------------------------------------------------------------
  typedef enum logic [3:0] {
    ALU_ADD  = 4'd0,
    ALU_SUB  = 4'd1,
    ALU_SLL  = 4'd2,
    ALU_SLT  = 4'd3,
    ALU_SLTU = 4'd4,
    ALU_XOR  = 4'd5,
    ALU_SRL  = 4'd6,
    ALU_SRA  = 4'd7,
    ALU_OR   = 4'd8,
    ALU_AND  = 4'd9
  } alu_op_e;

  // Immediate formats. IMM_Z is the 5-bit CSR immediate (rs1 field),
  // zero-extended.
  typedef enum logic [2:0] {
    IMM_I = 3'd0,
    IMM_S = 3'd1,
    IMM_B = 3'd2,
    IMM_U = 3'd3,
    IMM_J = 3'd4,
    IMM_Z = 3'd5
  } imm_type_e;

  typedef enum logic [1:0] {
    OPA_RS1  = 2'd0,
    OPA_PC   = 2'd1,
    OPA_ZERO = 2'd2
  } opa_sel_e;

  typedef enum logic {
    OPB_RS2 = 1'b0,
    OPB_IMM = 1'b1
  } opb_sel_e;

  typedef enum logic [1:0] {
    WB_ALU = 2'd0,
    WB_MEM = 2'd1,
    WB_PC4 = 2'd2,
    WB_CSR = 2'd3
  } wb_sel_e;

  // Multiply result selection; funct3[1:0] of MUL/MULH/MULHSU/MULHU.
  typedef enum logic [1:0] {
    MUL_LO   = 2'b00,  // low word, signedness irrelevant
    MUL_HSS  = 2'b01,  // high word, signed x signed
    MUL_HSU  = 2'b10,  // high word, signed x unsigned
    MUL_HUU  = 2'b11   // high word, unsigned x unsigned
  } mul_op_e;

  // Divide operation; funct3[1:0] of DIV/DIVU/REM/REMU.
  typedef enum logic [1:0] {
    DIV_DIV  = 2'b00,
    DIV_DIVU = 2'b01,
    DIV_REM  = 2'b10,
    DIV_REMU = 2'b11
  } div_op_e;

  // CSR access type; funct3[1:0] of the Zicsr encodings. funct3[2]
  // selects the immediate form and is carried separately.
  typedef enum logic [1:0] {
    CSR_RW = 2'b01,
    CSR_RS = 2'b10,
    CSR_RC = 2'b11
  } csr_op_e;

  // Synchronous exception causes, as written to mcause.
  typedef enum logic [3:0] {
    EXC_INST_MISALIGNED  = 4'd0,
    EXC_ILLEGAL          = 4'd2,
    EXC_BREAKPOINT       = 4'd3,
    EXC_LOAD_MISALIGNED  = 4'd4,
    EXC_STORE_MISALIGNED = 4'd6,
    EXC_ECALL_M          = 4'd11
  } exc_cause_e;

  // ---------------------------------------------------------------------
  // Decoded control word.
  //
  // rd_we is only asserted when rd != x0, so hazard logic may compare
  // register addresses without re-checking for x0. rs1_re/rs2_re mark
  // operands that the instruction actually consumes.
  //
  // csr_re/csr_we follow the Zicsr side-effect rules: CSRRW/CSRRWI with
  // rd == x0 do not read; CSRRS/CSRRC with rs1 == x0 and CSRRSI/CSRRCI
  // with uimm == 0 do not write.
  // ---------------------------------------------------------------------
  typedef struct packed {
    logic        illegal;
    logic [4:0]  rs1;
    logic [4:0]  rs2;
    logic [4:0]  rd;
    logic        rs1_re;
    logic        rs2_re;
    logic        rd_we;
    alu_op_e     alu_op;
    opa_sel_e    opa_sel;
    opb_sel_e    opb_sel;
    logic [31:0] imm;
    wb_sel_e     wb_sel;
    logic        branch;
    logic [2:0]  br_op;
    logic        jal;
    logic        jalr;
    logic        mem_re;
    logic        mem_we;
    logic [2:0]  mem_size;
    logic        mul;
    mul_op_e     mul_op;
    logic        div;
    div_op_e     div_op;
    logic        csr;
    csr_op_e     csr_op;
    logic [11:0] csr_addr;
    logic        csr_re;
    logic        csr_we;
    logic        fence;
    logic        fence_i;
    logic        ecall;
    logic        ebreak;
    logic        mret;
    logic        wfi;
  } ctrl_t;

endpackage
/* verilator lint_on UNUSEDPARAM */
