// RV32 instruction encoders and enumerations shared by testbenches.
//
// These are written directly from the ISA manual's format tables and
// are deliberately independent of the RTL: decoder tests encode an
// instruction here from chosen fields and check that the RTL recovers
// the same fields.

#ifndef TESSERA_RV32_H
#define TESSERA_RV32_H

#include <cstdint>

namespace rv32 {

// Must match ts_pkg::alu_op_e.
enum AluOp : uint32_t {
  ALU_ADD = 0,
  ALU_SUB = 1,
  ALU_SLL = 2,
  ALU_SLT = 3,
  ALU_SLTU = 4,
  ALU_XOR = 5,
  ALU_SRL = 6,
  ALU_SRA = 7,
  ALU_OR = 8,
  ALU_AND = 9,
  ALU_NUM_OPS = 10,
};

// Must match ts_pkg::imm_type_e.
enum ImmType : uint32_t {
  IMM_I = 0,
  IMM_S = 1,
  IMM_B = 2,
  IMM_U = 3,
  IMM_J = 4,
  IMM_Z = 5,
};

// Must match ts_pkg opa_sel_e / opb_sel_e / wb_sel_e.
enum OpaSel : uint32_t { OPA_RS1 = 0, OPA_PC = 1, OPA_ZERO = 2 };
enum OpbSel : uint32_t { OPB_RS2 = 0, OPB_IMM = 1 };
enum WbSel : uint32_t { WB_ALU = 0, WB_MEM = 1, WB_PC4 = 2, WB_CSR = 3 };

enum Opcode : uint32_t {
  OPC_LUI = 0x37,
  OPC_AUIPC = 0x17,
  OPC_JAL = 0x6f,
  OPC_JALR = 0x67,
  OPC_BRANCH = 0x63,
  OPC_LOAD = 0x03,
  OPC_STORE = 0x23,
  OPC_OP_IMM = 0x13,
  OPC_OP = 0x33,
  OPC_MISC_MEM = 0x0f,
  OPC_SYSTEM = 0x73,
};

inline uint32_t bits(uint32_t v, int hi, int lo) {
  return (v >> lo) & ((hi - lo == 31) ? 0xffffffffu : ((1u << (hi - lo + 1)) - 1));
}

inline uint32_t enc_r(uint32_t opc, uint32_t rd, uint32_t f3, uint32_t rs1,
                      uint32_t rs2, uint32_t f7) {
  return (f7 << 25) | (rs2 << 20) | (rs1 << 15) | (f3 << 12) | (rd << 7) | opc;
}

inline uint32_t enc_i(uint32_t opc, uint32_t rd, uint32_t f3, uint32_t rs1,
                      uint32_t imm) {
  return (bits(imm, 11, 0) << 20) | (rs1 << 15) | (f3 << 12) | (rd << 7) | opc;
}

inline uint32_t enc_s(uint32_t opc, uint32_t f3, uint32_t rs1, uint32_t rs2,
                      uint32_t imm) {
  return (bits(imm, 11, 5) << 25) | (rs2 << 20) | (rs1 << 15) | (f3 << 12) |
         (bits(imm, 4, 0) << 7) | opc;
}

inline uint32_t enc_b(uint32_t opc, uint32_t f3, uint32_t rs1, uint32_t rs2,
                      uint32_t imm) {
  return (bits(imm, 12, 12) << 31) | (bits(imm, 10, 5) << 25) | (rs2 << 20) |
         (rs1 << 15) | (f3 << 12) | (bits(imm, 4, 1) << 8) |
         (bits(imm, 11, 11) << 7) | opc;
}

inline uint32_t enc_u(uint32_t opc, uint32_t rd, uint32_t imm) {
  return (imm & 0xfffff000u) | (rd << 7) | opc;
}

inline uint32_t enc_j(uint32_t opc, uint32_t rd, uint32_t imm) {
  return (bits(imm, 20, 20) << 31) | (bits(imm, 10, 1) << 21) |
         (bits(imm, 11, 11) << 20) | (bits(imm, 19, 12) << 12) | (rd << 7) |
         opc;
}

// Sign-extend the low `width` bits of v.
inline uint32_t sext(uint32_t v, int width) {
  uint32_t m = 1u << (width - 1);
  v &= (width == 32) ? 0xffffffffu : ((1u << width) - 1);
  return (v ^ m) - m;
}

} // namespace rv32

#endif
