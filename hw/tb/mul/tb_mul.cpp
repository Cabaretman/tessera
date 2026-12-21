// ts_mul against a 128-bit reference.
//
// A new operation enters every cycle and its result is checked once it
// has crossed the stage register, which reloads on every edge.

#include "Vdut.h"
#include "tb.h"

namespace {

enum Op : uint32_t { MUL_LO = 0, MUL_HSS = 1, MUL_HSU = 2, MUL_HUU = 3 };
const char *const kName[] = {"mul", "mulh", "mulhsu", "mulhu"};

uint32_t ref(uint32_t op, uint32_t a, uint32_t b) {
  const __int128 sa = static_cast<int32_t>(a), ua = a;
  const __int128 sb = static_cast<int32_t>(b), ub = b;
  __int128 p;
  switch (op) {
  case MUL_HSS: p = sa * sb; break;
  case MUL_HSU: p = sa * ub; break;
  case MUL_HUU: p = ua * ub; break;
  default: return a * b;
  }
  return static_cast<uint32_t>(static_cast<unsigned __int128>(p) >> 32);
}

} // namespace

int main(int argc, char **argv) {
  tb::Test t("mul", argc, argv);
  Vdut dut;

  auto step = [&](uint32_t op, uint32_t a, uint32_t b) {
    dut.op_i = op;
    dut.a_i = a;
    dut.b_i = b;
    dut.clk_i = 0;
    dut.eval();
    dut.clk_i = 1;
    dut.eval();
    const uint32_t exp = ref(op, a, b);
    t.check(dut.result_o == exp,
            "%s 0x%08x 0x%08x: got 0x%08x expected 0x%08x", kName[op], a, b,
            dut.result_o, exp);
  };

  // Every op on every pair of boundary values.
  static const uint32_t edges[] = {0x00000000, 0x00000001, 0x00000002,
                                   0x0000ffff, 0x00010000, 0x7fffffff,
                                   0x80000000, 0x80000001, 0xfffffffe,
                                   0xffffffff, 0x0001ffff, 0xffff0000};
  for (uint32_t op = 0; op < 4; ++op)
    for (uint32_t a : edges)
      for (uint32_t b : edges)
        step(op, a, b);

  for (int n = 0; n < 1000000; ++n)
    step(t.below(4), t.operand(), t.operand());

  return t.finish();
}
