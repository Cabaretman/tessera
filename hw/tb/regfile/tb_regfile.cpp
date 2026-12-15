// ts_regfile: random read/write traffic against an array model.
//
// Reads are sampled before the clock edge, so with BYPASS enabled a
// same-cycle write to the read address must be visible immediately.

#include "Vdut.h"
#include "tb.h"

int main(int argc, char **argv) {
  tb::Test t("regfile", argc, argv);
  Vdut dut;
  uint32_t model[32] = {0};

  auto tick = [&] {
    dut.clk_i = 0;
    dut.eval();
    dut.clk_i = 1;
    dut.eval();
  };

  // Initialise every register so the model and the RTL agree.
  dut.we_i = 1;
  for (uint32_t r = 0; r < 32; ++r) {
    const uint32_t v = t.u32();
    dut.waddr_i = r;
    dut.wdata_i = v;
    tick();
    if (r != 0)
      model[r] = v;
  }

  for (int i = 0; i < 200000; ++i) {
    const bool we = t.coin();
    const uint32_t wa = t.below(32);
    const uint32_t wd = t.operand();
    // Bias reads towards the write address to exercise the bypass.
    const uint32_t ra = t.below(3) == 0 ? wa : t.below(32);
    const uint32_t rb = t.below(3) == 0 ? wa : t.below(32);

    dut.we_i = we;
    dut.waddr_i = wa;
    dut.wdata_i = wd;
    dut.raddr_a_i = ra;
    dut.raddr_b_i = rb;
    dut.clk_i = 0;
    dut.eval();

    auto expect = [&](uint32_t a) -> uint32_t {
      if (a == 0)
        return 0;
      if (we && wa == a)
        return wd;
      return model[a];
    };
    t.check(dut.rdata_a_o == expect(ra), "cycle %d port a x%u: got 0x%08x expected 0x%08x",
            i, ra, dut.rdata_a_o, expect(ra));
    t.check(dut.rdata_b_o == expect(rb), "cycle %d port b x%u: got 0x%08x expected 0x%08x",
            i, rb, dut.rdata_b_o, expect(rb));

    dut.clk_i = 1;
    dut.eval();
    if (we && wa != 0)
      model[wa] = wd;
  }

  // x0 must still read zero after many attempted writes.
  dut.we_i = 0;
  dut.raddr_a_i = 0;
  dut.raddr_b_i = 0;
  dut.eval();
  t.check_eq(dut.rdata_a_o, 0, "x0 port a");
  t.check_eq(dut.rdata_b_o, 0, "x0 port b");

  return t.finish();
}
