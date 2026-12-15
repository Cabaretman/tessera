// ts_branch: all funct3 values, including the two reserved ones.

#include "Vdut.h"
#include "tb.h"

static bool ref_taken(uint32_t f3, uint32_t a, uint32_t b) {
  const int32_t sa = static_cast<int32_t>(a);
  const int32_t sb = static_cast<int32_t>(b);
  switch (f3) {
  case 0: return a == b;
  case 1: return a != b;
  case 4: return sa < sb;
  case 5: return sa >= sb;
  case 6: return a < b;
  case 7: return a >= b;
  default: return false; // reserved
  }
}

int main(int argc, char **argv) {
  tb::Test t("branch", argc, argv);
  Vdut dut;

  for (int i = 0; i < 200000; ++i) {
    const uint32_t f3 = t.below(8);
    const uint32_t a = t.operand();
    // Equal operands are rare under random stimulus; force them often.
    const uint32_t b = t.below(4) == 0 ? a : t.operand();
    dut.op_i = f3;
    dut.a_i = a;
    dut.b_i = b;
    dut.eval();
    const bool exp = ref_taken(f3, a, b);
    t.check(dut.taken_o == exp, "f3=%u a=0x%08x b=0x%08x: got %u expected %u",
            f3, a, b, dut.taken_o, exp);
  }
  return t.finish();
}
