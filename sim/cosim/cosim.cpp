// cosim: run an ELF on ts_core in lockstep with tsim.
//
// The core and the reference each get their own copy of the memory
// map, built from tsim's bus model, so device behaviour (the syscon
// EXIT register in particular) is the same on both sides. A two-word
// stub at the reset vector jumps to the ELF entry point; tsim starts at
// the reset vector too and runs the same stub.
//
// Every instruction the core retires or traps on is matched against
// one tsim step, and the first difference stops the run with both
// records printed. A trap that hart_trap_fatal() calls fatal also
// stops it: no handler is installed, or tsim saw an access fault,
// which the core's bus cannot report.
//
// Interrupt lines come from the syscon IRQ register on each side. When
// the core reports an interrupt, tsim takes it in place of its next
// instruction, after checking that tsim also has it pending and
// enabled and that it is the one to take. The core may take an
// interrupt a few instructions later than tsim would, but not more
// than kIrqLatency.
//
// Two checks cover what retirement records cannot show. No fetch may
// go to a misaligned address. Every store the core sends to the bus
// must belong to the instruction that retires right after it; a store
// from a flushed instruction would otherwise go unnoticed whenever the
// re-executed store writes the same value.
//
// The cycle counter and the timer are not architectural state tsim can
// predict: a read of mcycle, cycle or time (or their high halves) takes
// the core's value, which is then copied into tsim's register file.
//
// Exit status:
//   0-255  value written to EXIT (low 8 bits), identical on both sides
//   2      usage or load error
//   3      fatal trap on the tsim side
//   4      retirement mismatch, or the core made a bad memory access
//   124    cycle limit reached
//
// 2, 3 and 4 overlap the guest's range; the message on stderr
// distinguishes them.

#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Vdut.h"
#include "Vdut___024root.h"
#include "verilated.h"

extern "C" {
#include "bus.h"
#include "elf.h"
#include "hart.h"
}

namespace {

constexpr int kExitUsage = 2;
constexpr int kExitException = 3;
constexpr int kExitMismatch = 4;
constexpr int kExitLimit = 124;

constexpr uint32_t kResetVector = ROM_BASE;

// Instructions the core may retire while tsim has an interrupt due.
constexpr int kIrqLatency = 32;

void usage(FILE *f) {
  std::fprintf(f, "usage: cosim [options] program.elf\n"
                  "  --trace           print each retired instruction\n"
                  "  --max-cycles=N    stop after N cycles (default 1e8)\n");
}

// Boot stub: lui t0, %hi(entry); jalr x0, %lo(entry)(t0).
void write_stub(struct bus *b, uint32_t entry) {
  const uint32_t lo = static_cast<uint32_t>(
      static_cast<int32_t>(entry << 20) >> 20);
  const uint32_t hi = entry - lo;
  const uint32_t stub[2] = {
      (hi & 0xfffff000u) | (5u << 7) | 0x37u,          // lui t0
      (lo << 20) | (5u << 15) | (0u << 7) | 0x67u,     // jalr x0, t0
  };
  uint8_t *p = bus_ptr(b, kResetVector, sizeof(stub));
  for (int i = 0; i < 2; ++i)
    for (int k = 0; k < 4; ++k)
      p[i * 4 + k] = static_cast<uint8_t>(stub[i] >> (8 * k));
}

void print_record(FILE *f, const char *who, uint64_t n,
                  const struct retire &r) {
  std::fprintf(f, "  %-4s %10" PRIu64 " %08" PRIx32 " %08" PRIx32
                  " next %08" PRIx32,
               who, n, r.pc, r.inst, r.next_pc);
  if (r.trap)
    std::fprintf(f, " trap");
  if (r.rd)
    std::fprintf(f, " x%-2u %08" PRIx32, r.rd, r.rd_val);
  if (r.mem)
    std::fprintf(f, " mem %08" PRIx32 " %s %0*" PRIx32, r.mem_addr,
                 r.mem_write ? "<-" : "->", static_cast<int>(2 * r.mem_size),
                 r.mem_val);
  std::fputc('\n', f);
}

// A CSR instruction reading one of the timing CSRs.
bool reads_timing_csr(uint32_t inst) {
  if ((inst & 0x7f) != 0x73 || ((inst >> 12) & 3) == 0)
    return false;
  switch (inst >> 20) {
  case 0xb00: case 0xb80: case 0xc00: case 0xc80: case 0xc01: case 0xc81:
    return true;
  default:
    return false;
  }
}

bool same(const struct retire &a, const struct retire &b) {
  if (a.pc != b.pc || a.inst != b.inst || a.next_pc != b.next_pc ||
      a.trap != b.trap || a.rd != b.rd || a.mem != b.mem)
    return false;
  if (a.rd && a.rd_val != b.rd_val)
    return false;
  if (a.mem && (a.mem_write != b.mem_write || a.mem_size != b.mem_size ||
                a.mem_addr != b.mem_addr || a.mem_val != b.mem_val))
    return false;
  return true;
}

class Cosim {
public:
  Cosim(VerilatedContext *ctx, bool trace) : dut_(ctx), trace_(trace) {}

  ~Cosim() {
    bus_free(&core_bus_);
    bus_free(&ref_bus_);
  }

  int load(const char *path) {
    const char *err;
    uint32_t entry, entry2;
    if (bus_init(&core_bus_, DRAM_DEFAULT_SIZE) != 0 ||
        bus_init(&ref_bus_, DRAM_DEFAULT_SIZE) != 0) {
      std::fprintf(stderr, "cosim: cannot allocate DRAM\n");
      return kExitUsage;
    }
    if (elf_load_file(&core_bus_, path, &entry, &err) != 0 ||
        elf_load_file(&ref_bus_, path, &entry2, &err) != 0) {
      std::fprintf(stderr, "cosim: %s: %s\n", path, err);
      return kExitUsage;
    }
    write_stub(&core_bus_, entry);
    write_stub(&ref_bus_, entry);
    return 0;
  }

  int run(uint64_t max_cycles) {
    dut_.clk_i = 0;
    dut_.rst_ni = 0;
    dut_.imem_rdata_i = 0;
    dut_.dmem_rdata_i = 0;
    dut_.mtime_i = 0;
    dut_.irq_soft_i = 0;
    dut_.irq_timer_i = 0;
    dut_.irq_ext_i = 0;
    dut_.eval();
    for (int i = 0; i < 2; ++i)
      tick();
    dut_.rst_ni = 1;
    dut_.eval();

    // The register file has no reset. Start tsim from the same values
    // so that a stray read of an unwritten register cannot diverge.
    hart_reset(&hart_, kResetVector);
    const auto *rf = dut_.rootp->ts_core__DOT__u_regfile__DOT__regs.m_storage;
    for (int i = 1; i < 32; ++i)
      hart_.x[i] = rf[i];

    for (uint64_t cycle = 0; cycle < max_cycles; ++cycle) {
      if (!tick())
        return kExitMismatch;
      if (store_sent_ &&
          !(dut_.rvfi_valid_o && dut_.rvfi_mem_valid_o && dut_.rvfi_mem_we_o &&
            !dut_.rvfi_trap_o &&
            (dut_.rvfi_mem_addr_o & ~3u) == store_addr_)) {
        std::fprintf(stderr, "cosim: core store to %08" PRIx32
                             " did not retire after %" PRIu64
                             " instructions\n", store_addr_, retired_);
        return kExitMismatch;
      }
      if (dut_.rvfi_valid_o) {
        int st = retire();
        if (st >= 0)
          return st;
      }
    }
    std::fprintf(stderr, "cosim: cycle limit reached after %" PRIu64
                         " instructions\n", retired_);
    return kExitLimit;
  }

private:
  // One rising edge: sample requests, clock, answer them. Returns false
  // if the core made an access the bus rejects.
  bool tick() {
    const bool ireq = dut_.imem_req_o && dut_.rst_ni;
    const uint32_t iaddr = dut_.imem_addr_o;
    const bool dreq = dut_.dmem_req_o && dut_.rst_ni;
    const bool dwe = dut_.dmem_we_o;
    const uint32_t daddr = dut_.dmem_addr_o;
    const uint32_t dbe = dut_.dmem_be_o;
    const uint32_t dwdata = dut_.dmem_wdata_o;

    dut_.clk_i = 1;
    dut_.eval();

    store_sent_ = dreq && dwe;
    store_addr_ = daddr;

    bool ok = true;
    if (ireq && (iaddr & 3) != 0) {
      // No fetch may go out to a misaligned address, even on a path
      // that is later flushed.
      std::fprintf(stderr, "cosim: core fetch from %08" PRIx32 "\n", iaddr);
      ok = false;
    }
    if (ireq) {
      // Fetches run ahead of the program and may leave memory on the
      // wrong path; those words are never executed.
      uint32_t inst = 0;
      if (bus_fetch(&core_bus_, iaddr, &inst) != 0)
        inst = 0;
      dut_.imem_rdata_i = inst;
    }
    if (dreq && dwe) {
      unsigned off, size;
      if (!decode_be(dbe, &off, &size) ||
          bus_store(&core_bus_, daddr + off, size, dwdata >> (8 * off)) != 0) {
        std::fprintf(stderr, "cosim: core store fault at %08" PRIx32
                             " be %x\n", daddr, dbe);
        ok = false;
      }
    } else if (dreq) {
      uint32_t v = 0;
      if (bus_load(&core_bus_, daddr, 4, &v) != 0) {
        std::fprintf(stderr, "cosim: core load fault at %08" PRIx32 "\n",
                     daddr);
        ok = false;
      }
      dut_.dmem_rdata_i = v;
    }

    // The lines follow the syscon register, which a store above may
    // just have changed.
    const uint32_t irq = core_bus_.syscon.irq;
    dut_.irq_soft_i = (irq >> 3) & 1;
    dut_.irq_timer_i = (irq >> 7) & 1;
    dut_.irq_ext_i = (irq >> 11) & 1;

    dut_.clk_i = 0;
    dut_.eval();
    return ok;
  }

  static bool decode_be(uint32_t be, unsigned *off, unsigned *size) {
    switch (be) {
    case 0x1: case 0x2: case 0x4: case 0x8:
      *size = 1;
      *off = static_cast<unsigned>(__builtin_ctz(be));
      return true;
    case 0x3: case 0xc:
      *size = 2;
      *off = be == 0x3 ? 0 : 2;
      return true;
    case 0xf:
      *size = 4;
      *off = 0;
      return true;
    default:
      return false;
    }
  }

  // Compare one retirement. Returns an exit status when the run is
  // over, -1 to continue.
  int retire() {
    struct retire core = {};
    core.pc = dut_.rvfi_pc_o;
    core.inst = dut_.rvfi_insn_o;
    core.next_pc = dut_.rvfi_next_pc_o;
    core.rd = dut_.rvfi_rd_o;
    core.rd_val = dut_.rvfi_rd_wdata_o;
    core.trap = dut_.rvfi_trap_o;
    core.mem = dut_.rvfi_mem_valid_o;
    if (core.mem) {
      core.mem_write = dut_.rvfi_mem_we_o;
      core.mem_size = dut_.rvfi_mem_size_o;
      core.mem_addr = dut_.rvfi_mem_addr_o;
      core.mem_val = dut_.rvfi_mem_data_o;
    }

    struct retire ref;
    int cause;
    hart_.mip = ref_bus_.syscon.irq;
    if (dut_.rvfi_intr_o) {
      // An interrupt due during WFI is taken after it, so that mepc is
      // the next instruction. tsim follows the core's choice of
      // instruction, so this one has to be checked here.
      if (core.inst == 0x10500073u) {
        std::fprintf(stderr, "cosim: core took an interrupt on a WFI after %"
                             PRIu64 " instructions\n", retired_);
        return kExitMismatch;
      }
      const int irq = hart_irq(&hart_);
      if (irq < 0) {
        std::fprintf(stderr, "cosim: core took an interrupt that tsim does "
                             "not have due (mip %03" PRIx32 " mie %03" PRIx32
                             " MIE %d) after %" PRIu64 " instructions\n",
                     hart_.mip, hart_.csr.mie_reg, hart_.csr.mie, retired_);
        print_record(stderr, "core", retired_, core);
        return kExitMismatch;
      }
      hart_interrupt(&hart_, &ref_bus_, &ref, irq);
      // The handler's mcause read shows which one the core took.
      cause = static_cast<int>(0x80000000u | static_cast<uint32_t>(irq));
    } else {
      cause = hart_step(&hart_, &ref_bus_, &ref);
      if (cause == HART_WFI) {
        std::fprintf(stderr, "cosim: core completed a WFI with no interrupt "
                             "due in tsim after %" PRIu64 " instructions\n",
                     retired_);
        print_record(stderr, "core", retired_, core);
        return kExitMismatch;
      }
    }
    if (hart_trap_fatal(&hart_, cause)) {
      std::fprintf(stderr, "cosim: tsim: %s at pc %08" PRIx32
                           " (tval %08" PRIx32 ") after %" PRIu64
                           " instructions\n",
                   exc_name(cause), ref.pc, hart_.tval, retired_);
      print_record(stderr, "core", retired_, core);
      return kExitException;
    }

    if (reads_timing_csr(ref.inst) && ref.rd && ref.rd == core.rd) {
      ref.rd_val = core.rd_val;
      hart_.x[ref.rd] = core.rd_val;
    }

    if (trace_)
      print_record(stdout, "", retired_, core);

    if (!same(core, ref)) {
      std::fprintf(stderr, "cosim: mismatch at instruction %" PRIu64 "\n",
                   retired_);
      print_record(stderr, "core", retired_, core);
      print_record(stderr, "tsim", retired_, ref);
      return kExitMismatch;
    }
    ++retired_;

    hart_.mip = ref_bus_.syscon.irq;
    if (hart_irq(&hart_) < 0) {
      irq_wait_ = 0;
    } else if (++irq_wait_ > kIrqLatency) {
      std::fprintf(stderr, "cosim: core did not take a due interrupt within "
                           "%d instructions\n", kIrqLatency);
      return kExitMismatch;
    }

    if (ref_bus_.syscon.exited) {
      if (!core_bus_.syscon.exited ||
          core_bus_.syscon.exit_code != ref_bus_.syscon.exit_code) {
        std::fprintf(stderr, "cosim: EXIT differs\n");
        return kExitMismatch;
      }
      return static_cast<int>(ref_bus_.syscon.exit_code & 0xff);
    }
    return -1;
  }

  Vdut dut_;
  bool trace_;
  struct bus core_bus_ = {};
  struct bus ref_bus_ = {};
  struct hart hart_ = {};
  uint64_t retired_ = 0;
  int irq_wait_ = 0;         // retirements with an interrupt due in tsim
  bool store_sent_ = false;  // a store went to the bus at the last edge
  uint32_t store_addr_ = 0;
};

} // namespace

int main(int argc, char **argv) {
  const char *path = nullptr;
  bool trace = false;
  uint64_t max_cycles = 100000000ull;

  for (int i = 1; i < argc; ++i) {
    const char *a = argv[i];
    if (!std::strcmp(a, "--trace")) {
      trace = true;
    } else if (!std::strncmp(a, "--max-cycles=", 13)) {
      char *end;
      max_cycles = std::strtoull(a + 13, &end, 0);
      if (*end != '\0' || a[13] == '\0') {
        usage(stderr);
        return kExitUsage;
      }
    } else if (!std::strcmp(a, "-h") || !std::strcmp(a, "--help")) {
      usage(stdout);
      return 0;
    } else if (a[0] == '-' || path) {
      usage(stderr);
      return kExitUsage;
    } else {
      path = a;
    }
  }
  if (!path) {
    usage(stderr);
    return kExitUsage;
  }

  VerilatedContext ctx;
  ctx.randReset(2);
  Cosim sim(&ctx, trace);
  if (int st = sim.load(path))
    return st;
  return sim.run(max_cycles);
}
