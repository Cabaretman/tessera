// Core-level testbench for ts_core.
//
// The core runs from a memory model with the same synchronous timing on
// both ports: a request sampled at a rising edge is answered on the
// rdata input before the next one. Code lives in the boot ROM at
// 0x0001_0000, data in DRAM at 0x8000_0000, and a store to the syscon
// EXIT register ends the run.
//
// Tests:
//
//  - directed programs with hand-computed register results: ALU
//    operations, a loop on a backward branch, every load width;
//  - hazard tests: each producer kind (ALU, LUI, load, JAL link, MUL,
//    DIV, CSR read) followed at distance 1 to 4 by each consumer kind
//    (rs1, rs2, store data, branch operand, load address), and three back-to-back
//    branches in every taken/not-taken combination;
//  - random programs with no scheduling constraints, run on the core
//    and on tsim's hart. Final registers and the data region must
//    match;
//  - WFI with the timer line raised by the harness some cycles later,
//    with and without mstatus.MIE: the WFI must wait until then,
//    retire once, and an interrupt must follow it with mepc past it.
//    No program can produce this: a line a program raises is up by the
//    time any later instruction reaches WB.
//
// Every directed and hazard program is also run on tsim and compared
// in full, so a test cannot pass on a wrong expectation that happens
// to agree with the core.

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
uint32_t beq(uint32_t rs1, uint32_t rs2, int32_t off) {
  return enc_b(OPC_BRANCH, 0, rs1, rs2, static_cast<uint32_t>(off));
}
uint32_t lw(uint32_t rd, uint32_t rs1, int32_t imm) {
  return enc_i(OPC_LOAD, rd, 2, rs1, static_cast<uint32_t>(imm));
}
uint32_t jal(uint32_t rd, int32_t off) {
  return enc_j(OPC_JAL, rd, static_cast<uint32_t>(off));
}

class Program {
public:
  // Byte offset of the next instruction from the start of the program.
  uint32_t here() const { return static_cast<uint32_t>(words_.size()) * 4; }

  void emit(uint32_t inst) { words_.push_back(inst); }

  void nops(int n) {
    for (int i = 0; i < n; ++i)
      emit(kNop);
  }

  // Load an arbitrary 32-bit constant: LUI with the rounded upper part,
  // then ADDI with the signed low 12 bits.
  void li(uint32_t rd, uint32_t v) {
    uint32_t lo = sext(v, 12);
    emit(lui(rd, v - lo));
    emit(addi(rd, rd, static_cast<int32_t>(lo)));
  }

  void patch(uint32_t off, uint32_t inst) { words_.at(off / 4) = inst; }

  // Write EXIT, then a few NOPs so that the fetches running ahead of
  // the store stay inside the program.
  void finish() {
    li(kRegExit, SYSCON_BASE);
    emit(sw(0, kRegExit, SYSCON_EXIT));
    nops(8);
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
  int watch_retired = 0;      // retirements at the watched pc
  uint64_t watch_cycle = 0;   // cycle of the first of them
  uint32_t init_regs[32] = {}; // register file after reset
  uint32_t regs[32] = {};
  std::vector<uint8_t> data;
};

class Harness {
public:
  explicit Harness(VerilatedContext *ctx) : dut_(ctx) {}

  // irq_at: cycle from which the timer interrupt line is held high, 0
  // for never. watch_pc: a pc whose retirements are counted.
  Result run(const std::vector<uint32_t> &code,
             const std::vector<uint8_t> &data, uint64_t max_cycles,
             uint64_t irq_at = 0, uint32_t watch_pc = 0) {
    code_ = code;
    data_ = data;
    Result r;

    dut_.clk_i = 0;
    dut_.rst_ni = 0;
    dut_.imem_rdata_i = 0;
    dut_.dmem_rdata_i = 0;
    dut_.mtime_i = 0;
    dut_.irq_soft_i = 0;
    dut_.irq_timer_i = 0;
    dut_.irq_ext_i = 0;
    dut_.eval();
    tick();
    tick();
    dut_.rst_ni = 1;
    dut_.eval();

    // The register file has no reset and starts from random values.
    // tsim is given the same values so that a program that reads a
    // register before writing it still compares.
    const auto *rf0 = dut_.rootp->ts_core__DOT__u_regfile__DOT__regs.m_storage;
    for (int i = 1; i < 32; ++i)
      r.init_regs[i] = rf0[i];

    uint64_t drain = 0;
    while (r.cycles < max_cycles) {
      dut_.irq_timer_i = irq_at && r.cycles >= irq_at;
      bool exit_store = tick();
      ++r.cycles;
      if (dut_.rvfi_valid_o && watch_pc && dut_.rvfi_pc_o == watch_pc &&
          !dut_.rvfi_trap_o && r.watch_retired++ == 0)
        r.watch_cycle = r.cycles;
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

// Run the same image on tsim, starting from the given register values.
// Returns false if tsim did not reach EXIT.
bool run_reference(const std::vector<uint32_t> &code,
                   const std::vector<uint8_t> &data, const uint32_t *init,
                   Result &r) {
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
  for (int i = 1; i < 32; ++i)
    hart.x[i] = init[i];
  bool ok = false;
  for (int n = 0; n < 1000000; ++n) {
    const int cause = hart_step(&hart, &bus, &ret);
    if (hart_trap_fatal(&hart, cause)) {
      std::printf("[core] tsim: %s at pc %08x tval %08x\n",
                  exc_name(cause), ret.pc, hart.tval);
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

// Run a program on the core and on tsim and require identical final
// registers and data. Returns the core's result for further checks.
Result run_both(tb::Test &t, Harness &h, const Program &p,
                const std::vector<uint8_t> &data, const char *what) {
  Result ref;
  Result dut = h.run(p.words(), data, 16 * (p.words().size() + 64));
  if (!t.check(run_reference(p.words(), data, dut.init_regs, ref),
               "%s: tsim did not reach EXIT", what))
    return dut;
  if (!t.check(dut.exited, "%s: core did not reach EXIT", what))
    return dut;

  for (int i = 1; i < 32; ++i)
    t.check(dut.regs[i] == ref.regs[i], "%s: x%d got 0x%08x expected 0x%08x",
            what, i, dut.regs[i], ref.regs[i]);
  for (size_t i = 0; i < data.size(); ++i)
    if (!t.check(dut.data[i] == ref.data[i],
                 "%s: data[0x%03zx] got 0x%02x expected 0x%02x", what, i,
                 dut.data[i], ref.data[i]))
      break;
  return dut;
}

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
  p.emit(add(14, 0, 0));                                    // 0
  p.finish();

  std::vector<uint8_t> data(kDataSize, 0);
  Result r = run_both(t, h, p, data, "directed_arith");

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
  t.check_eq(r.regs[11], kCodeBase + 11 * 4 + 0x1000, "x11 auipc");
  t.check_eq(r.regs[12], 0xdeadaeefu ^ 0xfffffff9u, "x12 xor");
  t.check_eq(r.regs[13], 0xefu, "x13 andi");
  t.check_eq(r.regs[14], 0, "x14 x0 unchanged");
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
  Result r = run_both(t, h, p, data, "directed_loop");

  const uint32_t fib30 = 832040; // 0x000cb228
  t.check_eq(r.regs[1], fib30, "fib(30)");
  t.check_eq(r.regs[3], 0, "loop counter");
  t.check_eq(r.regs[5], 0x00000028u, "lb");
  t.check_eq(r.regs[6], 0x000000b2u, "lbu");
  t.check_eq(r.regs[7], 0x0000000cu, "lh");
  t.check_eq(r.regs[8], 0x0000b228u, "lhu");
  t.check_eq(r.regs[9], fib30, "lw");
}

// ---------------------------------------------------------------------
// Hazards
// ---------------------------------------------------------------------

enum Producer { P_ALU, P_LUI, P_LOAD, P_JAL, P_MUL, P_DIV, P_CSR, P_NUM };
enum Consumer { C_RS1, C_RS2, C_STORE, C_BRANCH, C_LOAD_ADDR, C_NUM };

const char *const kProducerName[] = {"alu", "lui", "load", "jal",
                                     "mul", "div", "csr"};
const char *const kConsumerName[] = {"rs1", "rs2", "store", "branch",
                                     "load-addr"};

// Producer writes x5, consumer reads it `gap` instructions later. The
// consumer leaves its result in x6, which is checked against a value
// computed here. x7 holds the value x5 should have, for the branch
// consumer, and x31 the data base.
void hazard_case(tb::Test &t, Harness &h, Producer pk, Consumer ck, int gap) {
  char what[64];
  std::snprintf(what, sizeof(what), "hazard %s->%s gap %d", kProducerName[pk],
                kConsumerName[ck], gap);

  std::vector<uint8_t> data(kDataSize, 0);
  auto put32 = [&](uint32_t off, uint32_t v) {
    for (int i = 0; i < 4; ++i)
      data[off + i] = static_cast<uint8_t>(v >> (8 * i));
  };

  // For the load-address consumer x5 must be a data address that LUI can
  // produce too; the word there is what the consumer loads.
  const uint32_t addr_val = kDataBase;
  const uint32_t word_at_addr = 0x600dcafe;
  put32(0, word_at_addr);

  Program p;
  p.emit(lui(kRegData, kDataBase));
  p.li(6, 0x55);
  p.nops(4);

  uint32_t v = 0;
  switch (pk) {
  case P_ALU:
    v = (ck == C_LOAD_ADDR) ? addr_val : 0x12345678;
    p.li(5, v); // the ADDI is the producer
    break;
  case P_LUI:
    v = (ck == C_LOAD_ADDR) ? addr_val : 0xabcde000;
    p.emit(lui(5, v));
    break;
  case P_LOAD:
    v = (ck == C_LOAD_ADDR) ? addr_val : 0x89abcdef;
    put32(0x40, v);
    p.emit(lw(5, kRegData, 0x40));
    break;
  case P_MUL:
    // x5 = x8 * x9 with x8 = 1, so x5 = x9. Both are set well ahead.
    v = (ck == C_LOAD_ADDR) ? addr_val : 0x7654321f;
    p.li(8, 1);
    p.li(9, v);
    p.nops(4);
    p.emit(enc_r(OPC_OP, 5, 0, 8, 9, 0x01));
    break;
  case P_DIV:
    // x5 = x9 / x8 with x8 = 1, so x5 = x9, after a full-length divide.
    v = (ck == C_LOAD_ADDR) ? addr_val : 0x6543210f;
    p.li(8, 1);
    p.li(9, v);
    p.nops(4);
    p.emit(enc_r(OPC_OP, 5, 5, 9, 8, 0x01)); // divu
    break;
  case P_CSR:
    // x5 = mscratch, written well ahead.
    v = (ck == C_LOAD_ADDR) ? addr_val : 0x5a5a1234;
    p.li(9, v);
    p.emit(enc_i(OPC_SYSTEM, 0, 1, 9, 0x340)); // csrrw x0, mscratch, x9
    p.nops(4);
    p.emit(enc_i(OPC_SYSTEM, 5, 2, 0, 0x340)); // csrrs x5, mscratch, x0
    break;
  default: // P_JAL: link value is the address after the JAL
    if (ck == C_LOAD_ADDR)
      return; // not a data address
    v = kCodeBase + p.here() + 4;
    p.emit(jal(5, 4));
    break;
  }
  // For the branch consumer x7 = v, set early so it is not a hazard.
  // Patched into the start of the program.
  p.nops(gap);

  uint32_t exp6 = 0;
  switch (ck) {
  case C_RS1:
    p.emit(addi(6, 5, 1));
    exp6 = v + 1;
    break;
  case C_RS2:
    p.emit(enc_r(OPC_OP, 6, 4, 0, 5, 0)); // xor x6, x0, x5
    exp6 = v;
    break;
  case C_STORE:
    p.emit(sw(5, kRegData, 0x80));
    p.nops(4);
    p.emit(lw(6, kRegData, 0x80));
    exp6 = v;
    break;
  case C_BRANCH:
    // Taken only if the forwarded x5 is right; the skipped instruction
    // is in the branch shadow, so this also checks the flush.
    p.emit(beq(5, 7, 8));
    p.emit(addi(6, 0, -1));
    exp6 = 0x55;
    break;
  default: // C_LOAD_ADDR
    p.emit(lw(6, 5, 0));
    exp6 = word_at_addr;
    break;
  }
  p.nops(4);
  p.finish();

  if (ck == C_BRANCH) {
    // x7 = v ahead of everything else: prepend by rebuilding.
    Program q;
    q.li(7, v);
    const uint32_t shift = q.here();
    for (uint32_t w : p.words())
      q.emit(w);
    // A JAL link value moves with the code.
    if (pk == P_JAL) {
      Program r;
      r.li(7, v + shift);
      for (uint32_t w : p.words())
        r.emit(w);
      q = r;
    }
    p = q;
  }

  Result r = run_both(t, h, p, data, what);
  if (pk == P_JAL && ck == C_BRANCH)
    return; // exact value covered by tsim comparison
  t.check(r.regs[6] == exp6, "%s: x6 got 0x%08x expected 0x%08x", what,
          r.regs[6], exp6);
}

void hazards(tb::Test &t, Harness &h) {
  for (int pk = 0; pk < P_NUM; ++pk)
    for (int ck = 0; ck < C_NUM; ++ck)
      for (int gap = 0; gap < 4; ++gap)
        hazard_case(t, h, static_cast<Producer>(pk), static_cast<Consumer>(ck),
                    gap);
}

// Three branches in a row, each to its own landing pad. The first taken
// branch decides x6; if none is taken, execution falls through.
void back_to_back_branches(tb::Test &t, Harness &h) {
  for (int mask = 0; mask < 8; ++mask) {
    char what[48];
    std::snprintf(what, sizeof(what), "branches taken mask %d", mask);

    Program p;
    p.emit(addi(1, 0, 1));
    p.emit(addi(2, 0, (mask & 1) ? 1 : 2));
    p.emit(addi(3, 0, (mask & 2) ? 1 : 2));
    p.emit(addi(4, 0, (mask & 4) ? 1 : 2));
    p.emit(addi(6, 0, 0));
    // b1 at +0, b2 at +4, b3 at +8, fall-through at +12; pads follow.
    const uint32_t b = p.here();
    p.emit(beq(1, 2, 0));
    p.emit(beq(1, 3, 0));
    p.emit(beq(1, 4, 0));
    p.emit(addi(6, 6, 1));
    p.emit(jal(0, 0));
    const uint32_t l1 = p.here();
    p.emit(addi(6, 6, 2));
    p.emit(jal(0, 0));
    const uint32_t l2 = p.here();
    p.emit(addi(6, 6, 4));
    p.emit(jal(0, 0));
    const uint32_t l3 = p.here();
    p.emit(addi(6, 6, 8));
    const uint32_t end = p.here();
    p.patch(b + 0, beq(1, 2, static_cast<int32_t>(l1 - b)));
    p.patch(b + 4, beq(1, 3, static_cast<int32_t>(l2 - b - 4)));
    p.patch(b + 8, beq(1, 4, static_cast<int32_t>(l3 - b - 8)));
    p.patch(b + 16, jal(0, static_cast<int32_t>(end - b - 16)));
    p.patch(l1 + 4, jal(0, static_cast<int32_t>(end - l1 - 4)));
    p.patch(l2 + 4, jal(0, static_cast<int32_t>(end - l2 - 4)));
    p.finish();

    uint32_t exp = (mask & 1) ? 2 : (mask & 2) ? 4 : (mask & 4) ? 8 : 1;
    std::vector<uint8_t> data(kDataSize, 0);
    Result r = run_both(t, h, p, data, what);
    t.check(r.regs[6] == exp, "%s: x6 got %u expected %u", what, r.regs[6],
            exp);
  }
}

// ---------------------------------------------------------------------
// Random programs against tsim
// ---------------------------------------------------------------------

// Registers are drawn mostly from a small set so that most instructions
// depend on one of the few before them.
uint32_t pick_reg(tb::Test &t) {
  return t.below(4) ? 1 + t.below(6) : 1 + t.below(29); // x1..x29
}

void gen_random(tb::Test &t, Program &p, int n) {
  for (uint32_t r = 1; r < 30; ++r)
    p.li(r, t.operand());
  p.emit(lui(kRegData, kDataBase));

  // Forward branches and jumps are patched once their target exists.
  struct Fixup {
    uint32_t at;     // byte offset of the branch, JAL or AUIPC
    uint32_t target; // index of the target instruction
    uint32_t inst;
    int kind; // 0 branch, 1 jal, 2 auipc+jalr
  };
  std::vector<Fixup> fix;
  std::vector<uint32_t> no_target; // JALRs: landing there skips the AUIPC

  for (int i = 0; i < n; ++i) {
    const uint32_t idx = p.here() / 4;
    uint32_t rd = pick_reg(t), rs1 = pick_reg(t), rs2 = pick_reg(t);
    switch (t.below(12)) {
    case 0:
    case 1:
    case 2: {
      static const uint32_t f3f7[][2] = {
          {0, 0}, {0, 0x20}, {1, 0}, {2, 0}, {3, 0},    {4, 0},    {5, 0},
          {5, 0x20}, {6, 0}, {7, 0}, {0, 0x01}, {1, 0x01}, {2, 0x01},
          {3, 0x01}, {4, 0x01}, {5, 0x01}, {6, 0x01}, {7, 0x01}};
      const auto &f = f3f7[t.below(18)];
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
      if (t.below(3) == 0) {
        // CSRRW/CSRRS/CSRRC or an immediate form on mscratch.
        p.emit(enc_i(OPC_SYSTEM, rd, 1 + t.below(3) + (t.coin() ? 4 : 0),
                     rs1, 0x340));
        break;
      }
      p.emit(t.coin() ? lui(rd, t.u32()) : enc_u(OPC_AUIPC, rd, t.u32()));
      break;
    case 6:
    case 7: {
      static const uint32_t ld_f3[] = {0, 1, 2, 4, 5};
      uint32_t f3 = ld_f3[t.below(5)];
      uint32_t off = t.below(kDataSize / 2) & ~((1u << (f3 & 3)) - 1);
      p.emit(enc_i(OPC_LOAD, rd, f3, kRegData, off));
      break;
    }
    case 8: {
      uint32_t f3 = t.below(3);
      uint32_t off = t.below(kDataSize / 2) & ~((1u << f3) - 1);
      p.emit(enc_s(OPC_STORE, f3, kRegData, rs2, off));
      break;
    }
    case 9:
    case 10: {
      static const uint32_t br_f3[] = {0, 1, 4, 5, 6, 7};
      uint32_t inst = enc_b(OPC_BRANCH, br_f3[t.below(6)], rs1, rs2, 0);
      fix.push_back({p.here(), idx + 1 + t.below(4), inst, 0});
      p.emit(inst);
      break;
    }
    default:
      if (t.coin()) {
        uint32_t inst = enc_j(OPC_JAL, rd, 0);
        fix.push_back({p.here(), idx + 1 + t.below(4), inst, 1});
        p.emit(inst);
      } else {
        // AUIPC then JALR straight away, so the base is forwarded from
        // MEM. Bit 0 of the offset is set at random; the core must
        // clear it.
        uint32_t tmp = pick_reg(t);
        fix.push_back({p.here(), idx + 2 + t.below(4),
                       enc_i(OPC_JALR, rd, 0, tmp, t.below(2)), 2});
        p.emit(enc_u(OPC_AUIPC, tmp, 0));
        p.emit(enc_i(OPC_JALR, rd, 0, tmp, 0));
        no_target.push_back(idx + 1);
      }
      break;
    }
  }
  // Landing pad for jumps past the last random instruction.
  p.nops(8);

  for (const Fixup &f : fix) {
    uint32_t ti = f.target;
    while (std::find(no_target.begin(), no_target.end(), ti) !=
           no_target.end())
      ++ti;
    const uint32_t off = ti * 4 - f.at;
    if (f.kind == 0)
      p.patch(f.at, f.inst | enc_b(0, 0, 0, 0, off));
    else if (f.kind == 1)
      p.patch(f.at, f.inst | enc_j(0, 0, off));
    else
      // The offset is relative to the AUIPC and adds to the bit-0
      // noise already in the immediate.
      p.patch(f.at + 4, f.inst + (off << 20));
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

    char what[32];
    std::snprintf(what, sizeof(what), "program %d", k);
    run_both(t, h, p, data, what);
  }
}

} // namespace

// WFI woken by the harness. With MIE set, the timer interrupt is taken
// after the WFI; the handler records mepc and mcause and disables the
// timer so that it is not taken again.
void directed_wfi(tb::Test &t, Harness &h, bool take) {
  const char *what = take ? "wfi, MIE set" : "wfi, MIE clear";
  constexpr uint64_t kIrqAt = 300;
  constexpr uint32_t kWfi = 0x10500073, kMret = 0x30200073;
  auto csrw = [](uint32_t csr, uint32_t rs1) {
    return enc_i(OPC_SYSTEM, 0, 1, rs1, csr);
  };
  auto csrr = [](uint32_t rd, uint32_t csr) {
    return enc_i(OPC_SYSTEM, rd, 2, 0, csr);
  };

  Program p;
  p.li(1, 0);                        // patched: handler address
  p.emit(csrw(0x305, 1));            // mtvec
  p.emit(addi(2, 0, 0x80));
  p.emit(csrw(0x304, 2));            // mie = MTIE
  p.emit(take ? enc_i(OPC_SYSTEM, 0, 6, 8, 0x300) : kNop);  // csrsi MIE
  p.emit(addi(5, 0, 0));
  p.emit(addi(6, 0, 0));
  p.emit(addi(7, 0, 0));
  const uint32_t wfi = p.here();
  p.emit(kWfi);
  p.emit(addi(5, 5, 1));
  p.nops(2);
  p.finish();
  const uint32_t handler = p.here();
  p.emit(csrr(6, 0x341));            // mepc
  p.emit(csrr(7, 0x342));            // mcause
  p.emit(csrw(0x304, 0));            // mie = 0
  p.emit(kMret);
  const uint32_t lo = sext(kCodeBase + handler, 12);
  p.patch(0, lui(1, kCodeBase + handler - lo));
  p.patch(4, addi(1, 1, static_cast<int32_t>(lo)));

  std::vector<uint8_t> data(kDataSize, 0);
  Result r = h.run(p.words(), data, 2000, kIrqAt, kCodeBase + wfi);
  if (!t.check(r.exited, "%s: no EXIT", what))
    return;
  t.check(r.watch_retired == 1, "%s: WFI retired %d times", what,
          r.watch_retired);
  t.check(r.watch_cycle > kIrqAt, "%s: WFI retired at cycle %llu, line "
          "raised at %llu", what,
          static_cast<unsigned long long>(r.watch_cycle),
          static_cast<unsigned long long>(kIrqAt));
  t.check_eq(r.regs[5], 1, "wfi: x5");
  t.check_eq(r.regs[6], take ? kCodeBase + wfi + 4 : 0, "wfi: mepc");
  t.check_eq(r.regs[7], take ? 0x80000007u : 0, "wfi: mcause");
}

int main(int argc, char **argv) {
  tb::Test t("core", argc, argv);
  VerilatedContext ctx;
  ctx.randReset(2);
  ctx.randSeed(static_cast<int>(t.u32() & 0x7fffffff));
  Harness h(&ctx);

  directed_arith(t, h);
  directed_loop(t, h);
  hazards(t, h);
  back_to_back_branches(t, h);
  directed_wfi(t, h, true);
  directed_wfi(t, h, false);
  random_vs_tsim(t, h, 300, 300);

  return t.finish();
}
