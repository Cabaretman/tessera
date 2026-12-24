// ts_div against a reference that follows the M-extension table for
// division by zero and signed overflow.
//
// Built twice: as "div" for the 32-bit unit the core uses, with
// boundary pairs and random operands, and as "div8" with WIDTH = 8,
// where every operand pair of every operation is checked. The width is
// passed in as DIV_WIDTH.
//
// Each divide also checks the timing: done_o must rise exactly WIDTH + 1
// cycles after start, or one cycle after for the two special cases, and
// start_i must be ignored while the unit is busy. Some divides are
// killed part way, after which the unit must be idle in the next cycle
// and the following divide must be unaffected.

#include <cstdint>

#include "Vdut.h"
#include "tb.h"

#ifndef DIV_WIDTH
#define DIV_WIDTH 32
#endif

namespace {

constexpr int W = DIV_WIDTH;
constexpr uint64_t kMask = (W == 64) ? ~0ull : ((1ull << W) - 1);

enum Op : uint32_t { DIV = 0, DIVU = 1, REM = 2, REMU = 3 };
const char *const kName[] = {"div", "divu", "rem", "remu"};

int64_t sval(uint64_t v) {
  v &= kMask;
  return (v >> (W - 1)) ? static_cast<int64_t>(v) - (1ll << W)
                        : static_cast<int64_t>(v);
}

bool special(uint32_t op, uint64_t a, uint64_t b) {
  const bool sgn = op == DIV || op == REM;
  return b == 0 || (sgn && a == (1ull << (W - 1)) && b == kMask);
}

uint64_t ref(uint32_t op, uint64_t a, uint64_t b) {
  a &= kMask;
  b &= kMask;
  switch (op) {
  case DIVU:
    return b == 0 ? kMask : a / b;
  case REMU:
    return b == 0 ? a : a % b;
  case DIV:
    if (b == 0)
      return kMask;
    if (a == (1ull << (W - 1)) && b == kMask)
      return a;
    return static_cast<uint64_t>(sval(a) / sval(b)) & kMask; // truncates
  default: // REM
    if (b == 0)
      return a;
    if (a == (1ull << (W - 1)) && b == kMask)
      return 0;
    return static_cast<uint64_t>(sval(a) % sval(b)) & kMask;
  }
}

class Bench {
public:
  explicit Bench(tb::Test &t) : t_(t) {
    dut_.clk_i = 0;
    dut_.rst_ni = 0;
    dut_.start_i = 0;
    dut_.kill_i = 0;
    dut_.eval();
    tick();
    dut_.rst_ni = 1;
    dut_.eval();
  }

  void check(uint32_t op, uint64_t a, uint64_t b) {
    dut_.op_i = op;
    dut_.a_i = a;
    dut_.b_i = b;
    dut_.start_i = 1;
    tick();
    // Garbage on the inputs while busy must not matter.
    dut_.start_i = 1;
    dut_.op_i = (op + 1) & 3;
    dut_.a_i = ~a;
    dut_.b_i = a;

    const int expect = special(op, a, b) ? 1 : W + 1;
    int cycles = 1;
    while (!dut_.done_o && cycles < W + 8) {
      tick();
      ++cycles;
    }
    // done_o is first seen after `cycles` edges from start.
    t_.check(dut_.done_o && cycles == expect,
             "%s 0x%llx 0x%llx: done after %d cycles, expected %d",
             kName[op], static_cast<unsigned long long>(a),
             static_cast<unsigned long long>(b), cycles, expect);
    const uint64_t exp = ref(op, a, b);
    const uint64_t got = static_cast<uint64_t>(dut_.result_o) & kMask;
    t_.check(got == exp, "%s 0x%llx 0x%llx: got 0x%llx expected 0x%llx",
             kName[op], static_cast<unsigned long long>(a),
             static_cast<unsigned long long>(b),
             static_cast<unsigned long long>(got),
             static_cast<unsigned long long>(exp));

    // The cycle after done the unit must be idle again.
    dut_.start_i = 0;
    tick();
    t_.check(!dut_.busy_o, "%s: still busy after done", kName[op]);
  }

  // Start a divide, kill it after `after` further cycles, then check
  // that the unit is idle. A kill in the start cycle wins over start.
  void kill(uint32_t op, uint64_t a, uint64_t b, int after) {
    dut_.op_i = op;
    dut_.a_i = a;
    dut_.b_i = b;
    dut_.start_i = 1;
    dut_.kill_i = after < 0;
    tick();
    for (int i = 0; i < after; ++i)
      tick();
    dut_.kill_i = 1;
    tick();
    dut_.kill_i = 0;
    dut_.start_i = 0;
    t_.check(!dut_.busy_o && !dut_.done_o,
             "%s killed after %d cycles: busy %d done %d", kName[op], after,
             dut_.busy_o, dut_.done_o);
  }

private:
  void tick() {
    dut_.clk_i = 1;
    dut_.eval();
    dut_.clk_i = 0;
    dut_.eval();
  }

  tb::Test &t_;
  Vdut dut_;
};

} // namespace

int main(int argc, char **argv) {
  tb::Test t(W == 32 ? "div" : "div8", argc, argv);
  Bench b(t);

  if (W <= 8) {
    for (uint32_t op = 0; op < 4; ++op)
      for (uint64_t x = 0; x <= kMask; ++x)
        for (uint64_t y = 0; y <= kMask; ++y)
          b.check(op, x, y);
    for (int n = 0; n < 20000; ++n) {
      b.kill(t.below(4), t.u32() & kMask, t.u32() & kMask,
             static_cast<int>(t.below(W + 3)) - 1);
      b.check(t.below(4), t.u32() & kMask, t.u32() & kMask);
    }
    return t.finish();
  }

  static const uint64_t edges[] = {
      0, 1, 2, 3, 7, kMask, kMask - 1, kMask >> 1, (kMask >> 1) + 1,
      (kMask >> 1) + 2, 0x10000, 0xffff};
  for (uint32_t op = 0; op < 4; ++op)
    for (uint64_t x : edges)
      for (uint64_t y : edges)
        b.check(op, x & kMask, y & kMask);

  for (int n = 0; n < 100000; ++n) {
    uint64_t y = t.operand();
    // Small divisors give long quotients.
    if (t.below(4) == 0)
      y &= 0xff;
    if (t.below(8) == 0)
      b.kill(t.below(4), t.operand(), t.operand(),
             static_cast<int>(t.below(W + 3)) - 1);
    b.check(t.below(4), t.operand(), y);
  }
  return t.finish();
}
