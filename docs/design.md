# Tessera system design

This document is the reference for the hardware and software
architecture. It describes the target system; `docs/status.md` records
what currently exists. Where the two disagree, the code and status file
are authoritative for the present and this document for intent.

## 1. Scope

Tessera is a complete computer designed from the gate level up and
exercised entirely in simulation:

- an RV32IMA processor core with machine, supervisor and user modes and
  Sv32 virtual memory;
- a system-on-chip with caches, an on-chip interconnect, interrupt
  controllers, a framebuffer display controller, a 2D blitter, input,
  block storage and audio devices;
- a C reference instruction-set simulator used as the golden model;
- an independent toolchain: assembler, linker and C compiler targeting
  the core;
- a Unix-like kernel, C library and userland;
- a windowing system, desktop and applications, including a game.

The design targets cycle-accurate simulation under Verilator first. RTL
is written to be synthesisable so that an FPGA bring-up remains
possible, but no board is assumed.

Non-goals: multi-hart SMP, out-of-order execution, floating point,
compressed instructions, 64-bit. Each is a reasonable later extension;
none is required for the system to boot to a desktop.

## 2. Repository layout

    hw/rtl/core/      processor core
    hw/rtl/mem/       caches, MMU, memories            (planned)
    hw/rtl/bus/       interconnect                     (planned)
    hw/rtl/periph/    peripherals                      (planned)
    hw/rtl/soc/       SoC top level                    (planned)
    hw/tb/            Verilator testbenches, one directory per unit
    hw/tb/common/     shared C++ harness and ISA encoders
    sim/tsim/         reference ISA simulator
    sim/tsys/         full-system Verilator harness    (planned)
    sw/tests/         bare-metal ISA and SoC tests     (planned)
    sw/boot/          boot ROM                         (planned)
    sw/kernel/        kernel                           (planned)
    sw/libc/          C library                        (planned)
    sw/user/          userland and applications        (planned)
    tools/tas/        assembler                        (planned)
    tools/tld/        linker                           (planned)
    tools/tc/         C compiler                       (planned)
    docs/             design, roadmap, status

## 3. Processor core

### 3.1 ISA

Target: RV32IMA_Zicsr_Zifencei, privilege specification 1.12, with M, S
and U modes and Sv32 translation. `misa` reports I, M, A, S, U.

Implementation choices where the specification permits latitude:

- Misaligned loads and stores trap (address-misaligned exceptions); no
  hardware misaligned support.
- FENCE is a full pipeline drain plus store-buffer drain; FENCE.I
  additionally invalidates the instruction cache.
- WFI waits in WB until an interrupt enabled in `mie` is pending, by
  sending fetch back to itself; an interrupt due at that point is taken
  on the next instruction.
- `mtval` is written with the faulting address or instruction bits for
  all exceptions that define a value.
- The decoder is strict: every reserved encoding raises illegal
  instruction.

### 3.2 Pipeline

Five stages, single issue, in order:

    IF   fetch from I-cache, next-PC select
    ID   decode, register read, hazard detection
    EX   ALU, branch resolution, address generation, CSR read
    MEM  D-cache access, AMO execution, store buffer
    WB   register writeback, retirement, trap entry

- Both memory ports read synchronously: an address issued in IF or MEM
  returns data in ID or WB. A cache hit has the same timing, so the
  stages do not change when the caches go in.
- The register file bypasses same-cycle writes to reads, so WB-to-ID
  needs no forwarding mux.
- EX takes forwarded operands from MEM and WB.
- A load followed by a dependent instruction stalls one cycle in ID.
  The fetch port has already moved on by then, so ID keeps the stalled
  instruction word in a skid register.
- Branches and JALR resolve in EX. The initial predictor is static
  not-taken, giving a two-cycle penalty on taken branches and jumps. JAL
  is redirected in ID. A BHT/BTB predictor is a later milestone.
- Multiply is a two-stage pipelined unit in EX/MEM. Divide is an
  iterative radix-2 unit that stalls EX for 33 cycles.
- Exceptions are recorded in the pipeline registers and taken at WB, so
  all traps are precise. Interrupts are sampled at WB on the oldest
  valid instruction, unless it is a load or store, which has already
  been to the bus, or WFI.

### 3.3 Control word

`ts_pkg::ctrl_t` is the decoded form of an instruction and is carried
from ID to WB. Its invariants:

- `rd_we` is set only if rd != x0; hazard logic compares addresses
  without re-checking for x0.
- `rs1_re`/`rs2_re` are set only for operands that are consumed, so
  hazards are not raised on don't-care fields.
- `csr_re`/`csr_we` implement the Zicsr side-effect rules.
- An illegal instruction has every side-effect flag clear.

### 3.4 Retirement trace

The core exports a retirement port modelled on RVFI: per retired
instruction, the PC, next PC, instruction word, rd address and value,
memory address, mask and data, and trap/interrupt flags. The full-system
harness compares this stream against `tsim` in lockstep. Any divergence
stops simulation with both states printed.

### 3.5 Privileged architecture

CSRs implemented: `mstatus` `misa` `medeleg` `mideleg` `mie` `mtvec`
`mcounteren` `mscratch` `mepc` `mcause` `mtval` `mip` `mcycle`
`minstret` `mhartid` `mvendorid` `marchid` `mimpid`, the supervisor
equivalents, `satp`, and the user-readable `cycle` `time` `instret`.
`mtvec`/`stvec` support direct and vectored modes.

### 3.6 Memory management

Sv32 with a hardware page-table walker. Separate fully associative
ITLB and DTLB, 16 entries each, refilled by a shared walker that issues
requests through the D-cache. A/D bits are updated by hardware.
SFENCE.VMA flushes the TLBs (selective flush by ASID and address is a
later optimisation; a full flush is architecturally correct).

## 4. Memory system

- L1 I-cache: 8 KiB, 2-way, 32-byte lines, read-only, invalidated by
  FENCE.I.
- L1 D-cache: 8 KiB, 2-way, 32-byte lines, write-back, write-allocate,
  one outstanding miss, LR/SC reservation tracked per line.
- No L2. Main memory is a DRAM model with configurable latency behind
  the cache refill port.
- Uncached regions: all MMIO. Cacheability is decided by a static PMA
  table on the address map.

## 5. Interconnect

The on-chip bus, `tbus`, is a simple request/response protocol with
valid/ready handshakes on both channels:

    request:  valid ready addr[31:0] we wdata[31:0] be[3:0] size[1:0] id
    response: valid ready rdata[31:0] err id

- One outstanding transaction per master at first; `id` reserves room
  for multiple.
- Bursts are not supported on `tbus`. Cache refills use a separate
  wide refill port to the memory controller.
- A crossbar decodes the address map and returns a bus error for
  unmapped addresses, which the core reports as an access fault.

Masters: core (I and D sides through the caches), framebuffer scanout
DMA, blitter DMA, block-device DMA, audio DMA.

## 6. Address map

    0x0001_0000  boot ROM         16 KiB   reset vector at base
    0x0200_0000  CLINT            64 KiB   msip, mtimecmp, mtime
    0x0C00_0000  PLIC             64 MiB   32 sources, M and S contexts
    0x1000_0000  UART0             4 KiB   16550-compatible subset
    0x1000_1000  PS/2 keyboard     4 KiB
    0x1000_2000  PS/2 mouse        4 KiB
    0x1000_3000  block device      4 KiB   DMA, 512-byte sectors
    0x1000_4000  system control    4 KiB   reset, poweroff, test exit
    0x1000_5000  display control   4 KiB   framebuffer base, mode, vsync
    0x1000_6000  blitter           4 KiB   fill/copy/blend, DMA
    0x1000_7000  audio             4 KiB   PCM ring buffer DMA
    0x8000_0000  DRAM             64 MiB   size configurable in sim

Addresses below the boot ROM are unmapped, so a null dereference in
M-mode faults.

## 7. Peripherals

- **UART**: 16550 register subset (RBR/THR, IER, IIR, LCR, LSR), 16-byte
  FIFOs, interrupt on RX data and TX empty. The harness connects it to
  the host terminal.
- **CLINT**: `msip`, `mtimecmp`, `mtime`; `mtime` advances at a fixed
  divisor of the core clock.
- **PLIC**: 32 sources, priorities 0-7, claim/complete, one context each
  for M and S mode.
- **Display**: 640x480, RGB565, framebuffer in DRAM fetched by a
  line-buffered DMA engine. Standard 640x480@60 timing generator. A
  vsync interrupt is raised at the start of vertical blanking.
- **Blitter**: rectangle fill, copy (overlap-safe) and alpha blend on
  RGB565 surfaces, programmed through registers, raising an interrupt
  on completion.
- **PS/2**: keyboard (scan code set 2) and mouse (standard 3-byte
  packets); the harness translates host input events.
- **Block device**: register-programmed DMA of N sectors between DRAM
  and a host-side disk image.
- **Audio**: 16-bit stereo PCM at 22.05 kHz from a DRAM ring buffer.
- **System control**: software reset, poweroff, and a test-exit
  register that ends simulation with a status code. Register 0x0 is
  EXIT: a 32-bit write ends simulation and the written value becomes
  the exit status. Other registers are added with the devices that
  need them.

## 8. Simulation

- **Unit testbenches** (`hw/tb/<unit>`): C++ against a C++ reference,
  randomised with boundary-biased operands, fixed default seed,
  overridable with `TB_SEED`. Every check must fail when the RTL is
  deliberately broken; new testbenches are mutation-checked by hand.
- **tsim**: C11 interpretive simulator implementing the same ISA,
  privilege model and device models at the register level. It is the
  golden model for co-simulation and a fast platform for software
  development.
- **tsys**: Verilator model of the full SoC. Loads an ELF or disk
  image, connects the UART to stdio, optionally renders the framebuffer
  through SDL2, and can dump frames to PPM for headless golden-image
  tests in CI.
- **Lockstep co-simulation**: tsys runs tsim alongside the RTL and
  compares every retired instruction.

## 9. Software

### 9.1 Toolchain

Bootstrapping uses GCC (`riscv64-unknown-elf`, `-march=rv32ima_zicsr
-mabi=ilp32`). The project's own toolchain replaces it in stages and GCC
is kept as a cross-check:

- **tas**: two-pass assembler, full RV32IMA and Zicsr, standard
  pseudo-instructions and directives, ELF32 relocatable output with the
  standard RISC-V relocations.
- **tld**: static linker with section merging, symbol resolution,
  relocation processing and a linker-script subset sufficient for the
  kernel and user programs.
- **tc**: C compiler for a practical C99 subset (no floating point, no
  VLAs, no complex), with its own preprocessor, an SSA-free three-address
  IR, linear-scan register allocation and the standard ilp32 calling
  convention.

### 9.2 Kernel

Monolithic, Unix-like, written in C with assembly entry and trap paths.
Sv32 higher-half kernel mapping, preemptive round-robin scheduler,
fork/exec/wait, a VFS with a native inode filesystem (`tfs`), pipes, a
TTY layer, signals, and drivers for every device in section 7. The
system call ABI follows the RISC-V Linux convention (number in a7,
arguments in a0-a5) with Tessera-specific numbering.

### 9.3 User space

A C library (stdio, string, stdlib, malloc, syscall wrappers), a shell,
core utilities, and a graphics stack: a framebuffer and input interface,
a 2D graphics library using the blitter, a compositing window server,
a widget toolkit, a desktop shell, a terminal emulator, a file manager,
an image viewer and a game.

## 10. Conventions

### 10.1 RTL

- SystemVerilog restricted to what Verilator 5 and Yosys accept.
- Module names `ts_<name>`; one module per file, file named after it.
- Ports suffixed `_i`, `_o`; clocks `clk_i`; resets `rst_ni`,
  active-low, asynchronous assert, synchronous deassert.
- `always_ff` for state, `always_comb` for logic; no latches.
- Shared types and constants live in `ts_pkg`.
- Lint with `verilator -Wall`; warnings are errors. Waivers are inline,
  scoped as tightly as possible, with a comment.

### 10.2 Software

- C11 for tools and simulators, C99 subset for code that `tc` must
  compile, C++17 only in testbenches.
- No dynamic allocation in the kernel outside its own allocators.

### 10.3 Testing

Every change keeps `make lint test` green. Hardware units get a
testbench before they are integrated. Software components get tests
that run under both tsim and tsys.
