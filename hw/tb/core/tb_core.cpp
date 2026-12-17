// Core-level testbench for ts_core.
//
// The core runs from a memory model with the same synchronous timing on
// both ports: a request sampled at a rising edge is answered on the
// rdata input before the next one. Code lives in the boot ROM at
// 0x0001_0000, data in DRAM at 0x8000_0000, and a store to the syscon
// EXIT register ends the run.
//
// This version of the core has no hazard handling, so every program
// here is scheduled for it: each instruction is followed by two NOPs.
// That covers both rules from ts_core.sv at once, the three-instruction
// producer/consumer distance and the two instructions that still
// execute after a taken branch or jump.
//
// Two kinds of test:
//
//  - directed programs with hand-computed register results, including
//    a backward-branch loop;
//  - random straight-line and forward-branching programs, run on the
//    core and on tsim's hart. Final registers and the data region must
//    match.

#include <algorithm>
#include <cstdint>
#include <vector>

#include "Vdut.h"
#include "Vdut___024root.h"
#include "rv32.h"
#include "tb.h"

extern "C" {
#include "bus.h"
#include "hart.h"
}

using namespace rv32;

namespace {

constexpr uint32_t kCodeBase = ROM_BASE;
constexpr uint32_t kCodeSize = ROM_SIZE;
constexpr uint32_t kDataBase = DRAM_BASE;
constexpr uint32_t kDataSize = 4096;
constexpr uint32_t kExitAddr = SYSCON_BASE + SYSCON_EXIT;
constexpr uint32_t kNop = 0x00000013;

// Reserved registers in generated programs.
constexpr uint32_t kRegExit = 30; // syscon base
constexpr uint32_t kRegData = 31; // data region base

// ---------------------------------------------------------------------
// Instruction helpers
// ---------------------------------------------------------------------

uint32_t addi(uint32_t rd, uint32_t rs1, int32_t imm) {
  return enc_i(OPC_OP_IMM, rd, 0, rs1, static_cast<uint32_t>(imm));
}
uint32_t lui(uint32_t rd, uint32_t imm) { return enc_u(OPC_LUI, rd, imm); }
uint32_t add(uint32_t rd, uint32_t rs1, uint32_t rs2) {
  return enc_r(OPC_OP, rd, 0, rs1, rs2, 0);
}
uint32_t sw(uint32_t rs2, uint32_t rs1, int32_t imm) {
  return enc_s(OPC_STORE, 2, rs1, rs2, static_cast<uint32_t>(imm));
}
uint32_t bne(uint32_t rs1, uint32_t rs2, int32_t off) {
  return enc_b(OPC_BRANCH, 1, rs1, rs2, static_cast<uint32_t>(off));
}

// A program in slots of three words: the instruction and two NOPs.
class Program {
public:
  // Byte offset of the next slot from the start of the program.
  uint32_t here() const { return static_cast<uint32_t>(words_.size()) * 4; }

  void emit(uint32_t inst) {
    words_.push_back(inst);
    words_.push_back(kNop);
    words_.push_back(kNop);
  }

  // Load an arbitrary 32-bit constant: LUI with the rounded upper part,
  // then ADDI with the signed low 12 bits.
  void li(uint32_t rd, uint32_t v) {
    uint32_t lo = sext(v, 12);
    emit(lui(rd, v - lo));
    emit(addi(rd, rd, static_cast<int32_t>(lo)));
  }

  void patch(uint32_t off, uint32_t inst) { words_.at(off / 4) = inst; }

  // Write EXIT, then enough NOPs that nothing after it is fetched from
  // past the end of the program before the run stops.
  void finish() {
    li(kRegExit, SYSCON_BASE);
    emit(sw(0, kRegExit, SYSCON_EXIT));
    for (int i = 0; i < 8; ++i)
      words_.push_back(kNop);
  }

  const std::vector<uint32_t> &words() const { return words_; }

private:
  std::vector<uint32_t> words_;
};

// ---------------------------------------------------------------------
// Memory model and core harness
// ---------------------------------------------------------------------

struct Result {
  bool exited = false;
  uint64_t cycles = 0;
  uint32_t regs[32] = {};
  std::vector<uint8_t> data;
};

class Harness {
public:
  explicit Harness(VerilatedContext *ctx) : dut_(ctx) {}

  Result run(const std::vector<uint32_t> &code,
             const std::vector<uint8_t> &data, uint64_t max_cycles) {
    code_ = code;
    data_ = data;
    Result r;

    dut_.clk_i = 0;
    dut_.rst_ni = 0;
    dut_.imem_rdata_i = 0;
    dut_.dmem_rdata_i = 0;
    dut_.eval();
    tick();
    tick();
    dut_.rst_ni = 1;
    dut_.eval();

    uint64_t drain = 0;
    while (r.cycles < max_cycles) {
      bool exit_store = tick();
      ++r.cycles;
      if (exit_store)
        r.exited = true;
      // Let the instruction ahead of the EXIT store finish writeback.
      if (r.exited && ++drain == 4)
        break;
    }

    const auto *rf = dut_.rootp->ts_core__DOT__u_regfile__DOT__regs.m_storage;
    for (int i = 1; i < 32; ++i)
      r.regs[i] = rf[i];
    r.data = data_;
    return r;
  }

private:
  // One rising edge. Requests are sampled before it, and read data is
  // driven after it. Returns true if a store to EXIT was taken.
  bool tick() {
    const bool ireq = dut_.imem_req_o;
    const uint32_t iaddr = dut_.imem_addr_o;
    const bool dreq = dut_.dmem_req_o && dut_.rst_ni;
    const bool dwe = dut_.dmem_we_o;
    const uint32_t daddr = dut_.dmem_addr_o;
    const uint32_t dbe = dut_.dmem_be_o;
    const uint32_t dwdata = dut_.dmem_wdata_o;

    dut_.clk_i = 1;
    dut_.eval();

    bool exit_store = false;
    if (ireq)
      dut_.imem_rdata_i = fetch(iaddr);
    if (dreq) {
      if (dwe) {
        if (daddr == kExitAddr)
          exit_store = true;
        else
          store(daddr, dbe, dwdata);
      } else {
        dut_.dmem_rdata_i = load(daddr);
      }
    }

    dut_.clk_i = 0;
    dut_.eval();
    return exit_store;
  }

  uint32_t fetch(uint32_t addr) const {
    uint32_t off = addr - kCodeBase;
    if (off < code_.size() * 4)
      return code_[off / 4];
    return 0; // illegal: ignored by this version of the core
  }

  uint32_t load(uint32_t addr) const {
    uint32_t off = addr - kDataBase;
    if (off >= data_.size())
      return 0xdeadbeef;
    return static_cast<uint32_t>(data_[off]) |
           static_cast<uint32_t>(data_[off + 1]) << 8 |
           static_cast<uint32_t>(data_[off + 2]) << 16 |
           static_cast<uint32_t>(data_[off + 3]) << 24;
  }

  void store(uint32_t addr, uint32_t be, uint32_t v) {
    uint32_t off = addr - kDataBase;
    if (off >= data_.size())
      return;
    for (int i = 0; i < 4; ++i)
      if (be & (1u << i))
        data_[off + i] = static_cast<uint8_t>(v >> (8 * i));
  }

  Vdut dut_;
  std::vector<uint32_t> code_;
  std::vector<uint8_t> data_;
};

// Run the same image on tsim. Returns false if tsim did not reach EXIT.
bool run_reference(const std::vector<uint32_t> &code,
                   const std::vector<uint8_t> &data, Result &r) {
  struct bus bus;
  struct hart hart;
  struct retire ret;

  if (bus_init(&bus, 1u << 20) != 0)
    return false;
  uint8_t *rom = bus_ptr(&bus, kCodeBase, code.size() * 4);
  uint8_t *dram = bus_ptr(&bus, kDataBase, data.size());
  for (size_t i = 0; i < code.size(); ++i)
    for (int b = 0; b < 4; ++b)
      rom[i * 4 + b] = static_cast<uint8_t>(code[i] >> (8 * b));
  std::copy(data.begin(), data.end(), dram);

  hart_reset(&hart, kCodeBase);
  bool ok = false;
  for (int n = 0; n < 1000000; ++n) {
    if (hart_step(&hart, &bus, &ret) != EXC_NONE) {
      std::printf("[core] tsim: %s at pc %08x tval %08x\n",
                  exc_name(hart.cause), hart.pc, hart.tval);
      break;
    }
    if (bus.syscon.exited) {
      ok = true;
      break;
    }
  }
  for (int i = 0; i < 32; ++i)
    r.regs[i] = hart.x[i];
  r.data.assign(dram, dram + data.size());
  r.exited = ok;
  bus_free(&bus);
  return ok;
}

// ---------------------------------------------------------------------
// Directed programs
// ---------------------------------------------------------------------

void directed_arith(tb::Test &t, Harness &h) {
  Program p;
  p.emit(addi(1, 0, 5));
  p.emit(addi(2, 0, -7));
  p.emit(add(3, 1, 2));                                     // -2
  p.emit(enc_r(OPC_OP, 4, 0, 1, 2, 0x20));                  // sub: 12
  p.emit(enc_r(OPC_OP, 5, 3, 1, 2, 0));                     // sltu: 1
  p.emit(enc_r(OPC_OP, 6, 2, 1, 2, 0));                     // slt: 0
  p.emit(enc_i(OPC_OP_IMM, 7, 1, 1, 28));                   // slli: 0x50000000
  p.emit(enc_i(OPC_OP_IMM, 8, 5, 2, 0x400 | 1));            // srai: -4
  p.emit(enc_i(OPC_OP_IMM, 9, 5, 2, 28));                   // srli: 0xf
  p.emit(lui(10, 0xdeadb000));
  p.emit(addi(10, 10, -0x111));                             // 0xdeadaeef
  p.emit(enc_u(OPC_AUIPC, 11, 0x1000));                     // pc + 0x1000
  p.emit(enc_r(OPC_OP, 12, 4, 10, 2, 0));                   // xor
  p.emit(enc_i(OPC_OP_IMM, 13, 7, 10, 0x0ff));              // andi
  // Write to x0 must not stick.
  p.emit(addi(0, 1, 1));
  p.emit(add(14, 0, 1));                                    // 5
  p.finish();

  std::vector<uint8_t> data(kDataSize, 0);
  Result r = h.run(p.words(), data, 2000);

  t.check(r.exited, "directed_arith: no EXIT");
  t.check_eq(r.regs[1], 5, "x1");
  t.check_eq(r.regs[2], 0xfffffff9u, "x2");
  t.check_eq(r.regs[3], 0xfffffffeu, "x3 add");
  t.check_eq(r.regs[4], 12, "x4 sub");
  t.check_eq(r.regs[5], 1, "x5 sltu");
  t.check_eq(r.regs[6], 0, "x6 slt");
  t.check_eq(r.regs[7], 0x50000000u, "x7 slli");
  t.check_eq(r.regs[8], 0xfffffffcu, "x8 srai");
  t.check_eq(r.regs[9], 0xfu, "x9 srli");
  t.check_eq(r.regs[10], 0xdeadaeefu, "x10 lui+addi");
  t.check_eq(r.regs[11], kCodeBase + 11 * 12 + 0x1000, "x11 auipc");
  t.check_eq(r.regs[12], 0xdeadaeefu ^ 0xfffffff9u, "x12 xor");
  t.check_eq(r.regs[13], 0xefu, "x13 andi");
  t.check_eq(r.regs[14], 5, "x14 x0 unchanged");
}

// Fibonacci by a loop that branches backwards, then stores the result
// and reads it back with every load width.
void directed_loop(tb::Test &t, Harness &h) {
  Program p;
  p.emit(addi(1, 0, 0));       // a
  p.emit(addi(2, 0, 1));       // b
  p.emit(addi(3, 0, 30));      // n
  uint32_t loop = p.here();
  p.emit(add(4, 1, 2));        // t = a + b
  p.emit(addi(1, 2, 0));       // a = b
  p.emit(addi(2, 4, 0));       // b = t
  p.emit(addi(3, 3, -1));      // n--
  p.emit(bne(3, 0, static_cast<int32_t>(loop - p.here())));
  p.emit(lui(kRegData, kDataBase));
  p.emit(sw(1, kRegData, 8));
  p.emit(enc_i(OPC_LOAD, 5, 0, kRegData, 8));   // lb
  p.emit(enc_i(OPC_LOAD, 6, 4, kRegData, 9));   // lbu
  p.emit(enc_i(OPC_LOAD, 7, 1, kRegData, 10));  // lh
  p.emit(enc_i(OPC_LOAD, 8, 5, kRegData, 8));   // lhu
  p.emit(enc_i(OPC_LOAD, 9, 2, kRegData, 8));   // lw
  p.finish();

  std::vector<uint8_t> data(kDataSize, 0);
  Result r = h.run(p.words(), data, 4000);

  const uint32_t fib30 = 832040; // 0x000cb228
  t.check(r.exited, "directed_loop: no EXIT");
  t.check_eq(r.regs[1], fib30, "fib(30)");
  t.check_eq(r.regs[3], 0, "loop counter");
  t.check_eq(r.regs[5], 0x00000028u, "lb");
  t.check_eq(r.regs[6], 0x000000b2u, "lbu");
  t.check_eq(r.regs[7], 0x0000000cu, "lh");
  t.check_eq(r.regs[8], 0x0000b228u, "lhu");
  t.check_eq(r.regs[9], fib30, "lw");
}

// ---------------------------------------------------------------------
// Random programs against tsim
// ---------------------------------------------------------------------

uint32_t pick_reg(tb::Test &t) { return 1 + t.below(29); } // x1..x29

void gen_random(tb::Test &t, Program &p, int n) {
  for (uint32_t r = 1; r < 30; ++r)
    p.li(r, t.operand());
  p.emit(lui(kRegData, kDataBase));

  // Forward branches and jumps are patched once their target slot
  // exists.
  struct Fixup {
    uint32_t at;
    uint32_t target_slot;
    uint32_t inst;
    int kind; // 0 branch, 1 jal, 2 jalr (at is the auipc)
  };
  std::vector<Fixup> fix;
  std::vector<uint32_t> jalr_slots; // never a target: AUIPC would be skipped
  uint32_t slot = p.here() / 12;

  for (int i = 0; i < n; ++i, ++slot) {
    uint32_t rd = pick_reg(t), rs1 = pick_reg(t), rs2 = pick_reg(t);
    switch (t.below(10)) {
    case 0:
    case 1:
    case 2: {
      static const uint32_t f3f7[][2] = {{0, 0}, {0, 0x20}, {1, 0}, {2, 0},
                                         {3, 0}, {4, 0},    {5, 0}, {5, 0x20},
                                         {6, 0}, {7, 0}};
      const auto &f = f3f7[t.below(10)];
      p.emit(enc_r(OPC_OP, rd, f[0], rs1, rs2, f[1]));
      break;
    }
    case 3:
    case 4: {
      uint32_t f3 = t.below(8);
      uint32_t imm = t.u32() & 0xfff;
      if (f3 == 1)
        imm &= 0x1f;
      else if (f3 == 5)
        imm = (imm & 0x1f) | (t.coin() ? 0x400 : 0);
      p.emit(enc_i(OPC_OP_IMM, rd, f3, rs1, imm));
      break;
    }
    case 5:
      p.emit(t.coin() ? lui(rd, t.u32()) : enc_u(OPC_AUIPC, rd, t.u32()));
      break;
    case 6: {
      static const uint32_t ld_f3[] = {0, 1, 2, 4, 5};
      uint32_t f3 = ld_f3[t.below(5)];
      uint32_t off = t.below(kDataSize / 2) & ~((1u << (f3 & 3)) - 1);
      p.emit(enc_i(OPC_LOAD, rd, f3, kRegData, off));
      break;
    }
    case 7: {
      uint32_t f3 = t.below(3);
      uint32_t off = t.below(kDataSize / 2) & ~((1u << f3) - 1);
      p.emit(enc_s(OPC_STORE, f3, kRegData, rs2, off));
      break;
    }
    case 8: {
      static const uint32_t br_f3[] = {0, 1, 4, 5, 6, 7};
      uint32_t inst = enc_b(OPC_BRANCH, br_f3[t.below(6)], rs1, rs2, 0);
      fix.push_back({p.here(), slot + 1 + t.below(4), inst, 0});
      p.emit(inst);
      break;
    }
    default:
      if (t.coin()) {
        uint32_t inst = enc_j(OPC_JAL, rd, 0);
        fix.push_back({p.here(), slot + 1 + t.below(4), inst, 1});
        p.emit(inst);
      } else {
        // AUIPC then JALR through it; bit 0 of the offset is set at
        // random to check that the core clears it.
        uint32_t tmp = pick_reg(t);
        fix.push_back({p.here(), slot + 2 + t.below(4),
                       enc_i(OPC_JALR, rd, 0, tmp, t.below(2)), 2});
        p.emit(enc_u(OPC_AUIPC, tmp, 0));
        p.emit(enc_i(OPC_JALR, rd, 0, tmp, 0));
        jalr_slots.push_back(++slot);
      }
      break;
    }
  }
  // Landing pad for jumps that run past the last random slot. Targets
  // are at most six slots ahead, one more if moved off a JALR.
  for (int i = 0; i < 8; ++i)
    p.emit(kNop);

  for (const Fixup &f : fix) {
    uint32_t ts = f.target_slot;
    while (std::find(jalr_slots.begin(), jalr_slots.end(), ts) !=
           jalr_slots.end())
      ++ts;
    uint32_t target = ts * 12;
    int32_t off = static_cast<int32_t>(target - f.at);
    if (f.kind == 0) {
      p.patch(f.at, f.inst | enc_b(0, 0, 0, 0, static_cast<uint32_t>(off)));
    } else if (f.kind == 1) {
      p.patch(f.at, f.inst | enc_j(0, 0, static_cast<uint32_t>(off)));
    } else {
      // The AUIPC is at f.at, the JALR one slot later; the offset is
      // relative to the AUIPC and added to the bit-0 noise already in
      // the immediate.
      p.patch(f.at + 12, f.inst + (static_cast<uint32_t>(off) << 20));
    }
  }
  p.finish();
}

void random_vs_tsim(tb::Test &t, Harness &h, int programs, int length) {
  for (int k = 0; k < programs; ++k) {
    Program p;
    gen_random(t, p, length);

    std::vector<uint8_t> data(kDataSize);
    for (auto &b : data)
      b = static_cast<uint8_t>(t.u32());

    Result ref;
    if (!t.check(run_reference(p.words(), data, ref),
                 "program %d: tsim did not reach EXIT", k))
      continue;
    Result dut = h.run(p.words(), data, 64 * (p.words().size() + 16));
    if (!t.check(dut.exited, "program %d: core did not reach EXIT", k))
      continue;

    for (int i = 1; i < 32; ++i)
      t.check(dut.regs[i] == ref.regs[i],
              "program %d: x%d got 0x%08x expected 0x%08x", k, i, dut.regs[i],
              ref.regs[i]);
    for (uint32_t i = 0; i < kDataSize; ++i)
      if (!t.check(dut.data[i] == ref.data[i],
                   "program %d: data[0x%03x] got 0x%02x expected 0x%02x", k,
                   i, dut.data[i], ref.data[i]))
        break;
  }
}

} // namespace

int main(int argc, char **argv) {
  tb::Test t("core", argc, argv);
  VerilatedContext ctx;
  ctx.randReset(2);
  ctx.randSeed(static_cast<int>(t.u32() & 0x7fffffff));
  Harness h(&ctx);

  directed_arith(t, h);
  directed_loop(t, h);
  random_vs_tsim(t, h, 200, 300);

  return t.finish();
}
