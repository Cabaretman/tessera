// ts_csr against a C++ model written from the table in ts_csr.sv.
//
// Each cycle drives one random access, the counter and interrupt
// inputs, and compares the combinational read data and illegal flag
// before the clock edge. Addresses mix every implemented CSR, the
// read-zero counter blocks, their neighbours, and random addresses, so
// both sides of every existence boundary are hit. Some cycles take a
// trap or an MRET instead of an access, as the core does from WB, and
// the mtvec and mepc outputs are checked every cycle.

#include <cstdint>
#include <vector>

#include "Vdut.h"
#include "tb.h"

namespace {

enum CsrOp : uint32_t { CSR_RW = 1, CSR_RS = 2, CSR_RC = 3 };

struct Model {
  bool mie = false, mpie = false;
  uint32_t mie_reg = 0, mtvec = 0, inhibit = 0;
  uint32_t mscratch = 0, mepc = 0, mcause = 0, mtval = 0;
  uint64_t mcycle = 0, minstret = 0;

  static bool zero_block(uint32_t a) {
    const uint32_t lo = a & 0x1f, hi = a >> 5;
    return lo >= 3 && (hi == 0x19 || hi == 0x58 || hi == 0x5c || hi == 0x60 ||
                       hi == 0x64);
  }

  // Returns false if the CSR does not exist.
  bool read(uint32_t a, uint64_t mtime, uint32_t mip, uint32_t &v) const {
    switch (a) {
    case 0x300: v = (mie << 3) | (mpie << 7) | 0x1800; return true;
    case 0x301: v = 0x40001100; return true;
    case 0x304: v = mie_reg; return true;
    case 0x305: v = mtvec; return true;
    case 0x310: v = 0; return true;
    case 0x320: v = inhibit; return true;
    case 0x340: v = mscratch; return true;
    case 0x341: v = mepc; return true;
    case 0x342: v = mcause; return true;
    case 0x343: v = mtval; return true;
    case 0x344: v = mip; return true;
    case 0xb00: case 0xc00: v = static_cast<uint32_t>(mcycle); return true;
    case 0xb80: case 0xc80: v = static_cast<uint32_t>(mcycle >> 32); return true;
    case 0xb02: case 0xc02: v = static_cast<uint32_t>(minstret); return true;
    case 0xb82: case 0xc82:
      v = static_cast<uint32_t>(minstret >> 32);
      return true;
    case 0xc01: v = static_cast<uint32_t>(mtime); return true;
    case 0xc81: v = static_cast<uint32_t>(mtime >> 32); return true;
    case 0xf11: case 0xf12: case 0xf13: case 0xf14: case 0xf15:
      v = 0;
      return true;
    default:
      v = 0;
      return zero_block(a);
    }
  }

  void trap(uint32_t cause, uint32_t pc, uint32_t tval) {
    mepc = pc & ~3u;
    mcause = cause;
    mtval = tval;
    mpie = mie;
    mie = false;
  }

  void mret() {
    mie = mpie;
    mpie = true;
  }

  void step(bool valid, uint32_t a, uint32_t op, bool we, uint32_t w,
            bool legal, uint32_t old, bool retire) {
    // Counting in this cycle follows mcountinhibit as it was before any
    // write in the same cycle.
    const uint32_t inh = inhibit;
    bool wrote_cycle = false, wrote_instret = false;
    if (valid && we && legal) {
      const uint32_t v = op == CSR_RS ? (old | w) : op == CSR_RC ? (old & ~w) : w;
      switch (a) {
      case 0x300: mie = (v >> 3) & 1; mpie = (v >> 7) & 1; break;
      case 0x304: mie_reg = v & 0x888; break;
      case 0x305: mtvec = v & ~2u; break;
      case 0x320: inhibit = v & 5; break;
      case 0x340: mscratch = v; break;
      case 0x341: mepc = v & ~3u; break;
      case 0x342: mcause = v; break;
      case 0x343: mtval = v; break;
      case 0xb00: mcycle = (mcycle & ~0xffffffffull) | v; wrote_cycle = true; break;
      case 0xb80:
        mcycle = (mcycle & 0xffffffffull) | (uint64_t{v} << 32);
        wrote_cycle = true;
        break;
      case 0xb02:
        minstret = (minstret & ~0xffffffffull) | v;
        wrote_instret = true;
        break;
      case 0xb82:
        minstret = (minstret & 0xffffffffull) | (uint64_t{v} << 32);
        wrote_instret = true;
        break;
      default: break;
      }
    }
    if (!wrote_cycle && !(inh & 1))
      ++mcycle;
    if (!wrote_instret && retire && !(inh & 4))
      ++minstret;
  }
};

const uint32_t kKnown[] = {
    0x300, 0x301, 0x304, 0x305, 0x310, 0x320, 0x340, 0x341, 0x342, 0x343,
    0x344, 0xb00, 0xb80, 0xb02, 0xb82, 0xc00, 0xc80, 0xc01, 0xc81, 0xc02,
    0xc82, 0xf11, 0xf12, 0xf13, 0xf14, 0xf15,
    // read-zero blocks and their edges
    0x323, 0x33f, 0x322, 0x321, 0xb03, 0xb1f, 0xb83, 0xb9f, 0xc03, 0xc1f,
    0xc83, 0xc9f, 0xb01, 0xb81, 0xba0, 0xc20, 0xca0,
    // nearby addresses that do not exist here
    0x302, 0x303, 0x306, 0x311, 0x345, 0x34a, 0xf10, 0xf16, 0x100, 0x180,
    0x7b0};

uint32_t pick_addr(tb::Test &t) {
  if (t.below(8))
    return kKnown[t.below(sizeof(kKnown) / sizeof(kKnown[0]))];
  return t.u32() & 0xfff;
}

} // namespace

int main(int argc, char **argv) {
  tb::Test t("csr", argc, argv);
  Vdut dut;
  Model m;

  dut.clk_i = 0;
  dut.rst_ni = 0;
  dut.valid_i = 0;
  dut.retire_i = 0;
  dut.trap_i = 0;
  dut.mret_i = 0;
  dut.eval();
  dut.clk_i = 1;
  dut.eval();
  dut.clk_i = 0;
  dut.rst_ni = 1;
  dut.eval();

  uint64_t mtime = 0;
  for (int n = 0; n < 1000000; ++n) {
    const uint32_t a = pick_addr(t);
    const uint32_t op = 1 + t.below(3);
    const bool we = t.below(4) != 0;
    // One cycle in 16 is a trap and one an MRET, with no access.
    const uint32_t event = t.below(16);
    const bool trap = event == 0, mret = event == 1;
    const bool valid = !trap && !mret && t.below(8) != 0;
    const uint32_t cause = t.coin() ? t.below(16) : t.u32();
    const uint32_t tpc = t.u32(), tval = t.operand();
    // Bias writes to the counters toward values near a carry.
    uint32_t w = t.operand();
    if ((a & 0xff) <= 0x82 && t.below(4) == 0)
      w = 0xfffffff0u + t.below(16);
    const bool retire = t.coin();
    const bool irq_s = t.coin(), irq_t = t.coin(), irq_e = t.coin();
    mtime += t.below(3);
    if (t.below(1000) == 0)
      mtime = 0xfffffff0ull + t.below(32);

    dut.valid_i = valid;
    dut.addr_i = a;
    dut.op_i = op;
    dut.we_i = we;
    dut.operand_i = w;
    dut.retire_i = retire;
    dut.mtime_i = mtime;
    dut.irq_soft_i = irq_s;
    dut.irq_timer_i = irq_t;
    dut.irq_ext_i = irq_e;
    dut.trap_i = trap;
    dut.trap_cause_i = cause;
    dut.trap_pc_i = tpc >> 2;
    dut.trap_tval_i = tval;
    dut.mret_i = mret;
    dut.eval();

    t.check(dut.mtvec_o == m.mtvec && dut.mepc_o == m.mepc,
            "mtvec_o 0x%08x mepc_o 0x%08x, expected 0x%08x 0x%08x",
            dut.mtvec_o, dut.mepc_o, m.mtvec, m.mepc);

    // Interrupt outputs, from the model's mie, MIE and the lines.
    const uint32_t due = ((irq_s << 3) | (irq_t << 7) | (irq_e << 11)) &
                         m.mie_reg;
    const bool take = m.mie && due != 0;
    t.check(dut.irq_wake_o == (due != 0) && dut.irq_take_o == take,
            "irq: due 0x%03x MIE %d: wake %d take %d", due, m.mie,
            dut.irq_wake_o, dut.irq_take_o);
    if (take)
      t.check(dut.irq_code_o == ((due & 0x800) ? 11u
                                 : (due & 0x8) ? 3u : 7u),
              "irq: due 0x%03x: code %u", due, dut.irq_code_o);

    const uint32_t mip = (irq_s << 3) | (irq_t << 7) | (irq_e << 11);
    uint32_t exp = 0;
    const bool exists = m.read(a, mtime, mip, exp);
    const bool legal = exists && !(we && (a >> 10) == 3);

    t.check(dut.illegal_o == !legal, "csr 0x%03x we=%d: illegal got %d", a,
            we, dut.illegal_o);
    if (exists)
      t.check(dut.rdata_o == exp, "csr 0x%03x: got 0x%08x expected 0x%08x", a,
              dut.rdata_o, exp);

    m.step(valid, a, op, we, w, legal, exp, retire);
    if (trap)
      m.trap(cause, tpc, tval);
    else if (mret)
      m.mret();
    dut.clk_i = 1;
    dut.eval();
    dut.clk_i = 0;
    dut.eval();
  }

  return t.finish();
}
