// ts_immgen: encode a random immediate in each format, check it is
// recovered exactly. Non-immediate fields are filled with random bits
// to catch any leakage from them.

#include "Vdut.h"
#include "rv32.h"
#include "tb.h"

using namespace rv32;

int main(int argc, char **argv) {
  tb::Test t("immgen", argc, argv);
  Vdut dut;

  for (int i = 0; i < 100000; ++i) {
    const uint32_t junk = t.u32();
    const uint32_t rd = bits(junk, 4, 0);
    const uint32_t f3 = bits(junk, 7, 5);
    const uint32_t rs1 = bits(junk, 12, 8);
    const uint32_t rs2 = bits(junk, 17, 13);
    const uint32_t opc = bits(junk, 24, 18);
    const uint32_t r = t.u32();

    struct Case {
      uint32_t type;
      uint32_t inst;
      uint32_t exp;
      const char *name;
    } cases[] = {
        {IMM_I, enc_i(opc, rd, f3, rs1, r), sext(r, 12), "I"},
        {IMM_S, enc_s(opc, f3, rs1, rs2, r), sext(r, 12), "S"},
        {IMM_B, enc_b(opc, f3, rs1, rs2, r), sext(r & ~1u, 13), "B"},
        {IMM_U, enc_u(opc, rd, r), r & 0xfffff000u, "U"},
        {IMM_J, enc_j(opc, rd, r), sext(r & ~1u, 21), "J"},
        {IMM_Z, enc_i(opc, rd, f3, rs1, r), rs1, "Z"},
    };

    for (const Case &c : cases) {
      dut.inst_i = c.inst;
      dut.type_i = c.type;
      dut.eval();
      t.check(dut.imm_o == c.exp, "%s inst=0x%08x: got 0x%08x expected 0x%08x",
              c.name, c.inst, dut.imm_o, c.exp);
    }
  }
  return t.finish();
}
