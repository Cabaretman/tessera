// ts_decoder: two complementary checks.
//
// 1. Constructive: pick an instruction class and random fields, encode
//    with rv32.h, and compare every control output against what the
//    chosen fields imply. Expectations come from the generator, not
//    from re-decoding the bits.
// 2. Legality sweep: random 32-bit words, compared against an
//    independent predicate for the supported ISA subset. Legal
//    encodings are rare among random words, so opcode-preserving
//    mutations of legal instructions are mixed in.

#include "Vdut.h"
#include "rv32.h"
#include "tb.h"

using namespace rv32;

namespace {

struct Exp {
  uint32_t inst = 0;
  const char *what = "";
  bool rs1_re = false, rs2_re = false, rd_we = false;
  bool cmp_alu = false;
  uint32_t alu_op = ALU_ADD;
  uint32_t opa = OPA_RS1, opb = OPB_IMM;
  bool cmp_imm = false;
  uint32_t imm = 0;
  uint32_t wb = WB_ALU;
  bool branch = false, jal = false, jalr = false;
  bool mem_re = false, mem_we = false;
  bool mul = false, div = false;
  bool csr = false, csr_re = false, csr_we = false;
  uint32_t csr_op = 0;
  bool fence = false, fence_i = false;
  bool ecall = false, ebreak = false, mret = false, wfi = false;
};

const uint32_t kLoadF3[] = {0, 1, 2, 4, 5};
const uint32_t kStoreF3[] = {0, 1, 2};
const uint32_t kBranchF3[] = {0, 1, 4, 5, 6, 7};

Exp gen(tb::Test &t) {
  Exp e;
  const uint32_t rd = t.below(32), rs1 = t.below(32), rs2 = t.below(32);
  const uint32_t r = t.u32();

  switch (t.below(15)) {
  case 0: // LUI
    e.what = "lui";
    e.inst = enc_u(OPC_LUI, rd, r);
    e.rd_we = rd != 0;
    e.cmp_alu = true;
    e.opa = OPA_ZERO;
    e.cmp_imm = true;
    e.imm = r & 0xfffff000u;
    break;
  case 1: // AUIPC
    e.what = "auipc";
    e.inst = enc_u(OPC_AUIPC, rd, r);
    e.rd_we = rd != 0;
    e.cmp_alu = true;
    e.opa = OPA_PC;
    e.cmp_imm = true;
    e.imm = r & 0xfffff000u;
    break;
  case 2: // JAL
    e.what = "jal";
    e.inst = enc_j(OPC_JAL, rd, r);
    e.rd_we = rd != 0;
    e.jal = true;
    e.cmp_alu = true;
    e.opa = OPA_PC;
    e.wb = WB_PC4;
    e.cmp_imm = true;
    e.imm = sext(r & ~1u, 21);
    break;
  case 3: // JALR
    e.what = "jalr";
    e.inst = enc_i(OPC_JALR, rd, 0, rs1, r);
    e.rd_we = rd != 0;
    e.rs1_re = true;
    e.jalr = true;
    e.cmp_alu = true;
    e.wb = WB_PC4;
    e.cmp_imm = true;
    e.imm = sext(r, 12);
    break;
  case 4: { // BRANCH
    e.what = "branch";
    e.inst = enc_b(OPC_BRANCH, kBranchF3[t.below(6)], rs1, rs2, r);
    e.rs1_re = e.rs2_re = true;
    e.branch = true;
    e.cmp_alu = true;
    e.opa = OPA_PC;
    e.cmp_imm = true;
    e.imm = sext(r & ~1u, 13);
    break;
  }
  case 5: // LOAD
    e.what = "load";
    e.inst = enc_i(OPC_LOAD, rd, kLoadF3[t.below(5)], rs1, r);
    e.rd_we = rd != 0;
    e.rs1_re = true;
    e.mem_re = true;
    e.cmp_alu = true;
    e.wb = WB_MEM;
    e.cmp_imm = true;
    e.imm = sext(r, 12);
    break;
  case 6: // STORE
    e.what = "store";
    e.inst = enc_s(OPC_STORE, kStoreF3[t.below(3)], rs1, rs2, r);
    e.rs1_re = e.rs2_re = true;
    e.mem_we = true;
    e.cmp_alu = true;
    e.cmp_imm = true;
    e.imm = sext(r, 12);
    break;
  case 7: { // OP-IMM
    static const uint32_t ops[8] = {ALU_ADD, ALU_SLL, ALU_SLT, ALU_SLTU,
                                    ALU_XOR, ALU_SRL, ALU_OR,  ALU_AND};
    const uint32_t f3 = t.below(8);
    uint32_t imm = r & 0xfff;
    e.alu_op = ops[f3];
    if (f3 == 1) {
      imm &= 0x1f;
    } else if (f3 == 5) {
      imm &= 0x1f;
      if (t.coin()) {
        imm |= 0x400;
        e.alu_op = ALU_SRA;
      }
    }
    e.what = "op-imm";
    e.inst = enc_i(OPC_OP_IMM, rd, f3, rs1, imm);
    e.rd_we = rd != 0;
    e.rs1_re = true;
    e.cmp_alu = true;
    e.cmp_imm = true;
    e.imm = sext(imm, 12);
    break;
  }
  case 8: { // OP
    static const struct { uint32_t f7, f3, op; } ops[] = {
        {0x00, 0, ALU_ADD}, {0x20, 0, ALU_SUB}, {0x00, 1, ALU_SLL},
        {0x00, 2, ALU_SLT}, {0x00, 3, ALU_SLTU}, {0x00, 4, ALU_XOR},
        {0x00, 5, ALU_SRL}, {0x20, 5, ALU_SRA}, {0x00, 6, ALU_OR},
        {0x00, 7, ALU_AND},
    };
    const auto &o = ops[t.below(10)];
    e.what = "op";
    e.inst = enc_r(OPC_OP, rd, o.f3, rs1, rs2, o.f7);
    e.rd_we = rd != 0;
    e.rs1_re = e.rs2_re = true;
    e.cmp_alu = true;
    e.alu_op = o.op;
    e.opb = OPB_RS2;
    break;
  }
  case 13: // MUL, MULH, MULHSU, MULHU
    e.what = "mul";
    e.inst = enc_r(OPC_OP, rd, t.below(4), rs1, rs2, 0x01);
    e.rd_we = rd != 0;
    e.rs1_re = e.rs2_re = true;
    e.mul = true;
    break;
  case 14: // DIV, DIVU, REM, REMU
    e.what = "div";
    e.inst = enc_r(OPC_OP, rd, 4 + t.below(4), rs1, rs2, 0x01);
    e.rd_we = rd != 0;
    e.rs1_re = e.rs2_re = true;
    e.div = true;
    break;
  case 9: // FENCE, arbitrary pred/succ/fm/rs1/rd
    e.what = "fence";
    e.inst = enc_i(OPC_MISC_MEM, rd, 0, rs1, r);
    e.fence = true;
    break;
  case 10:
    e.what = "fence.i";
    e.inst = enc_i(OPC_MISC_MEM, rd, 1, rs1, r);
    e.fence_i = true;
    break;
  case 11: // fixed SYSTEM encodings
    switch (t.below(4)) {
    case 0: e.what = "ecall"; e.inst = 0x00000073; e.ecall = true; break;
    case 1: e.what = "ebreak"; e.inst = 0x00100073; e.ebreak = true; break;
    case 2: e.what = "mret"; e.inst = 0x30200073; e.mret = true; break;
    default: e.what = "wfi"; e.inst = 0x10500073; e.wfi = true; break;
    }
    break;
  default: { // Zicsr
    const uint32_t op = 1 + t.below(3); // RW, RS, RC
    const bool imm_form = t.coin();
    const uint32_t f3 = op | (imm_form ? 4 : 0);
    const uint32_t csr = r & 0xfff;
    e.what = "csr";
    e.inst = enc_i(OPC_SYSTEM, rd, f3, rs1, csr);
    e.csr = true;
    e.csr_op = op;
    e.rd_we = rd != 0;
    e.rs1_re = !imm_form;
    e.wb = WB_CSR;
    e.csr_re = (op != 1) || (rd != 0);
    e.csr_we = (op == 1) || (rs1 != 0);
    if (imm_form) {
      e.cmp_imm = true;
      e.imm = rs1;
    }
    break;
  }
  }
  return e;
}

void eval(Vdut &dut, uint32_t inst) {
  dut.inst_i = inst;
  dut.eval();
}

void check_exp(tb::Test &t, Vdut &dut, const Exp &e) {
  eval(dut, e.inst);
  const uint32_t i = e.inst;
#define CK(field, val)                                                         \
  t.check(static_cast<uint32_t>(dut.field) == static_cast<uint32_t>(val),     \
          "%s 0x%08x: " #field " got 0x%x expected 0x%x", e.what, i,          \
          static_cast<uint32_t>(dut.field), static_cast<uint32_t>(val))
  CK(illegal_o, 0);
  CK(rs1_o, bits(i, 19, 15));
  CK(rs2_o, bits(i, 24, 20));
  CK(rd_o, bits(i, 11, 7));
  CK(rs1_re_o, e.rs1_re);
  CK(rs2_re_o, e.rs2_re);
  CK(rd_we_o, e.rd_we);
  if (e.cmp_alu) {
    CK(alu_op_o, e.alu_op);
    CK(opa_sel_o, e.opa);
    CK(opb_sel_o, e.opb);
  }
  if (e.cmp_imm)
    CK(imm_o, e.imm);
  if (e.rd_we)
    CK(wb_sel_o, e.wb);
  CK(branch_o, e.branch);
  if (e.branch)
    CK(br_op_o, bits(i, 14, 12));
  CK(jal_o, e.jal);
  CK(jalr_o, e.jalr);
  CK(mem_re_o, e.mem_re);
  CK(mem_we_o, e.mem_we);
  if (e.mem_re || e.mem_we)
    CK(mem_size_o, bits(i, 14, 12));
  CK(mul_o, e.mul);
  if (e.mul)
    CK(mul_op_o, bits(i, 13, 12));
  CK(div_o, e.div);
  if (e.div)
    CK(div_op_o, bits(i, 13, 12));
  CK(csr_o, e.csr);
  if (e.csr) {
    CK(csr_op_o, e.csr_op);
    CK(csr_addr_o, bits(i, 31, 20));
  }
  CK(csr_re_o, e.csr_re);
  CK(csr_we_o, e.csr_we);
  CK(fence_o, e.fence);
  CK(fence_i_o, e.fence_i);
  CK(ecall_o, e.ecall);
  CK(ebreak_o, e.ebreak);
  CK(mret_o, e.mret);
  CK(wfi_o, e.wfi);
#undef CK
}

// Independent legality predicate for RV32I + Zicsr + Zifencei, the
// four fixed SYSTEM encodings above and the M extension.
bool ref_legal(uint32_t i) {
  const uint32_t opc = bits(i, 6, 0), f3 = bits(i, 14, 12),
                 f7 = bits(i, 31, 25);
  switch (opc) {
  case OPC_LUI:
  case OPC_AUIPC:
  case OPC_JAL:
    return true;
  case OPC_JALR:
    return f3 == 0;
  case OPC_BRANCH:
    return f3 != 2 && f3 != 3;
  case OPC_LOAD:
    return f3 == 0 || f3 == 1 || f3 == 2 || f3 == 4 || f3 == 5;
  case OPC_STORE:
    return f3 <= 2;
  case OPC_OP_IMM:
    if (f3 == 1)
      return f7 == 0;
    if (f3 == 5)
      return f7 == 0 || f7 == 0x20;
    return true;
  case OPC_OP:
    if (f7 == 0)
      return true;
    if (f7 == 0x20)
      return f3 == 0 || f3 == 5;
    return f7 == 0x01; // M: every funct3
  case OPC_MISC_MEM:
    return f3 <= 1;
  case OPC_SYSTEM:
    if (f3 == 0)
      return i == 0x00000073 || i == 0x00100073 || i == 0x30200073 ||
             i == 0x10500073;
    return f3 != 4;
  default:
    return false;
  }
}

bool any_effect(const Vdut &d) {
  return d.rs1_re_o || d.rs2_re_o || d.rd_we_o || d.branch_o || d.jal_o ||
         d.jalr_o || d.mem_re_o || d.mem_we_o || d.mul_o || d.div_o ||
         d.csr_o || d.csr_re_o || d.csr_we_o || d.fence_o || d.fence_i_o ||
         d.ecall_o || d.ebreak_o || d.mret_o || d.wfi_o;
}

} // namespace

int main(int argc, char **argv) {
  tb::Test t("decoder", argc, argv);
  Vdut dut;

  for (int n = 0; n < 200000; ++n)
    check_exp(t, dut, gen(t));

  for (int n = 0; n < 400000; ++n) {
    uint32_t inst;
    switch (t.below(3)) {
    case 0:
      inst = t.u32();
      break;
    case 1: // legal opcode, random everything else
      inst = (t.u32() & ~0x7fu) | bits(gen(t).inst, 6, 0);
      break;
    default: // flip one or two bits of a legal instruction
      inst = gen(t).inst ^ (1u << t.below(32)) ^ (t.coin() ? 1u << t.below(32) : 0);
      break;
    }
    eval(dut, inst);
    const bool legal = ref_legal(inst);
    t.check(dut.illegal_o == !legal, "0x%08x: illegal got %u expected %u", inst,
            dut.illegal_o, !legal);
    if (!legal)
      t.check(!any_effect(dut), "0x%08x: illegal instruction has side effects",
              inst);
  }

  return t.finish();
}
