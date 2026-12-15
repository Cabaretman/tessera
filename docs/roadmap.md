# Roadmap

The work is divided into numbered increments, one per working day,
grouped into milestones. Each increment is sized to land as a short
series of commits that leaves `make lint test` green. An increment that
turns out larger than a day is split; the remainder becomes the next
increment and later numbers shift. `docs/status.md` records the last
completed increment and the next one.

Every increment states its acceptance criteria. An increment is done
only when its criteria hold in CI.

## M1: Core datapath (D001-D007)

**D001 Tree, build, CI, core datapath units**
`ts_pkg`, ALU, register file, immediate generator, branch unit, decoder
(RV32I + Zicsr + Zifencei). Verilator testbenches with reference models.
Makefile with `lint` and `test`; GitHub Actions running both.
Accept: all unit tests pass on fixed and run seeds; each testbench
detects a deliberately injected fault.

**D002 tsim: reference ISA simulator, RV32I**
`sim/tsim/` in C11. ELF32 loader, flat memory, RV32I execution, system
control test-exit register at 0x1000_4000 ends the run with a status
code, `--trace` prints one line per retired instruction.
Accept: unit tests for loader and a handful of hand-assembled programs
pass; `make tsim` builds warning-free with `-Wall -Wextra -Werror`.

**D003 Bare-metal test infrastructure**
`sw/tests/` with crt0, linker script for the address map, a test macro
header (pass/fail via test-exit), and directed assembly tests for every
RV32I instruction: arithmetic edge cases, all branch conditions, loads
and stores of every width and sign at every alignment, JAL/JALR
link-register behaviour. Built with GCC in CI.
Accept: all tests pass on tsim in CI.

**D004 Pipeline skeleton**
`ts_core` with IF/ID/EX/MEM/WB stages, pipeline registers carrying
`ctrl_t`, instruction and data memory ports (single-cycle SRAM model in
the testbench). No hazard handling yet; tests are scheduled with NOPs.
Accept: a NOP-padded arithmetic program produces the expected register
file contents in a core-level testbench.

**D005 Hazards and control flow**
EX forwarding from MEM/WB, load-use stall, branch/JALR resolution in EX
with flush, JAL redirect in ID.
Accept: directed hazard tests (every producer/consumer distance 1-3,
load-use, back-to-back branches) pass on RTL.

**D006 Retirement trace and lockstep co-simulation**
RVFI-style retirement port on `ts_core`. `sim/cosim/` links tsim as a
library into the Verilator harness and compares each retirement.
Accept: the D003 suite runs on RTL under lockstep with zero
mismatches; a deliberately broken ALU op is reported at the first
divergent instruction.

**D007 Random instruction generator**
`tools/tgen`: constrained-random RV32I programs (register pressure,
forwarding distances, branch density, memory traffic in a sandbox
region), terminated with test-exit.
Accept: CI runs 200 random programs per push under lockstep, zero
mismatches.

## M2: Extensions and privileged machine mode (D008-D014)

**D008 Multiply**: MUL/MULH/MULHSU/MULHU, two-stage pipelined in
EX/MEM; decoder and tsim support. Accept: unit testbench against a
64-bit reference; ISA tests; lockstep random tests with M enabled.

**D009 Divide**: DIV/DIVU/REM/REMU, iterative radix-2 with EX stall,
divide-by-zero and overflow results per spec. Accept: unit testbench
covering both corner cases exhaustively for small widths and randomly
for 32; lockstep tests.

**D010 CSR file**: machine-mode CSRs of design section 3.5, counters,
read-only and WARL behaviour, illegal access to non-existent CSRs.
Accept: CSR unit testbench; tsim parity; ISA tests for every CSR.

**D011 Synchronous exceptions**: illegal instruction, ECALL, EBREAK,
instruction/load/store address misaligned, MRET; precise trap at WB;
`mepc`/`mcause`/`mtval` correct. Accept: trap tests, lockstep.

**D012 Interrupts**: MTI, MSI, MEI; `mie`/`mip`; WFI; vectored `mtvec`.
Accept: interrupt tests with harness-driven interrupt lines.

**D013 Atomics**: LR.W/SC.W with reservation, AMO*.W in MEM.
Accept: ISA tests; lockstep random tests with A enabled.

**D014 Conformance**: port the I, M, A, Zicsr and privileged subsets of
the RISC-V architectural tests (signature comparison against tsim).
Accept: all ported tests pass in CI.

## M3: SoC and memory system (D015-D021)

**D015 tbus and crossbar**: protocol spec in this repo, crossbar with
address decode and bus-error responder. Accept: protocol checker and
randomised multi-target testbench.

**D016 Boot ROM, SRAM, UART**: ROM initialised from a hex file, 16550
subset UART with FIFOs. Accept: UART loopback testbench.

**D017 CLINT**: `mtime`/`mtimecmp`/`msip`. Accept: timer interrupt test
on the SoC.

**D018 SoC top and tsys**: `ts_soc` integrates core, bus, ROM, DRAM
model, UART, CLINT, system control. `sim/tsys` loads an ELF, routes UART
to stdio. Accept: a C "hello" built with GCC prints over UART in tsys
and tsim; lockstep holds through the SoC.

**D019 Instruction cache**: 8 KiB 2-way, refill port, FENCE.I.
Accept: cache testbench vs. memory model; self-modifying code test.

**D020 Data cache**: 8 KiB 2-way write-back, write-allocate, MMIO
bypass, LR/SC reservation. Accept: randomised coherence-with-memory
testbench; full ISA suite on the cached SoC.

**D021 Memory latency and performance counters**: configurable DRAM
latency, `mhpmcounter` events (I/D misses, stalls, branch mispredicts),
an integer benchmark set in `sw/bench`. Accept: benchmark results
recorded in `docs/perf.md`.

## M4: Supervisor mode and virtual memory (D022-D028)

**D022 S and U modes**: delegation, supervisor CSRs, SRET, privilege
checks on CSR access. **D023 Sv32 walker and TLBs**. **D024 Page
faults, A/D update, SUM/MXR, SFENCE.VMA**. **D025 PLIC** with M and S
contexts. **D026 tsim parity** for S-mode and Sv32. **D027 Privileged
test suite** (delegation, faults on every access type, TLB shootdown by
SFENCE.VMA). **D028 Constrained-random privileged stress** under
lockstep, plus functional coverage counters reported in CI.
Accept for each: directed tests plus lockstep with zero mismatches.

## M5: Display, input, storage (D029-D035)

**D029 Display controller**: timing generator, scanout DMA, line
buffer, vsync interrupt. **D030 tsys display**: SDL2 window when built
with `DISPLAY=1`; PPM frame dump for headless runs. **D031 PS/2
keyboard** and harness key injection. **D032 PS/2 mouse**. **D033 Block
device** with DMA and host image backing. **D034 System control**:
reset, poweroff, RTC. **D035 Boot ROM loader**: reads a kernel image
from the block device, passes a boot-info structure in a0/a1.
Accept for each: unit testbench and an SoC-level bare-metal test; D030
adds a golden-frame comparison test in CI.

## M6: Toolchain (D036-D048)

**D036 tas front end**: lexer, parser, full RV32IMA/Zicsr encoding,
directives (`.text .data .bss .section .globl .align .word .half .byte
.ascii .asciz .space .equ`). **D037 tas relocations and pseudos**: HI20,
LO12_I/S, BRANCH, JAL, CALL, PCREL_HI20/LO12; `li la call tail ret mv
not neg seqz` etc.; byte-identical output to GNU as on the D003 suite.
**D038 tld core**: ELF32 input, section merge, symbols, relocation.
**D039 tld scripts and archives**. **D040 tc preprocessor**. **D041 tc
parser and AST**. **D042 tc semantic analysis and types**. **D043 tc IR
and naive codegen** (ilp32 ABI). **D044 tc structs, unions, enums,
switch, varargs**. **D045 tc linear-scan register allocation**. **D046
tc test suite** (in-house C conformance tests, run on tsim). **D047
Toolchain switch-over**: the bare-metal tests and boot ROM build with
tas/tld/tc; GCC builds remain as a CI cross-check. **D048 Hardening**:
fuzzing tas and tc front ends, fixing findings.
Accept for each: tests in CI; D047 requires identical test results
under both toolchains.

## M7: Kernel (D049-D062)

**D049 Boot, console, traps, panic**. **D050 Page allocator,
kmalloc**. **D051 Kernel page tables, higher-half mapping**. **D052
Processes, context switch, timer preemption**. **D053 System call
entry, first user process**. **D054 fork/exec/wait/exit, ELF loader**.
**D055 VFS, file descriptors, pipes**. **D056 Block driver, buffer
cache**. **D057 tfs and host `mkfs.tfs`**. **D058 TTY layer** over UART
and keyboard. **D059 Signals, sleep, timers**. **D060 libc**. **D061
Shell and core utilities**. **D062 Kernel test suite** run in CI on tsim
and, with a reduced set, on tsys.
Accept for each: tests in CI; from D053 onward every test runs in user
mode.

## M8: Graphics and desktop (D063-D076)

**D063 /dev/fb0 and mmap**. **D064 Input event device**. **D065 tgfx**:
fill, blit, lines, clipping. **D066 Bitmap font and text rendering**.
**D067 Window server protocol** over shared memory and pipes. **D068
Compositor**: damage tracking, z-order, cursor. **D069 Decorations,
move/resize, focus**. **D070 Widget toolkit**. **D071 Terminal
emulator**. **D072 Desktop shell**: panel, launcher, clock. **D073 File
manager**. **D074 Image viewer**. **D075 Blitter RTL**. **D076 Blitter
driver and tgfx acceleration**.
Accept for each: golden-frame tests in CI where output is visual.

## M9: Game, audio, performance (D077-D083)

**D077 Game runtime**: fixed-point math, sprites, frame pacing on vsync.
**D078-D079 Game**: an original tile-based action game, design note in
`docs/game.md`, levels and scoring. **D080 Audio device RTL and
driver**. **D081 Sound in the game**. **D082 Boot-to-desktop CI test**:
headless tsys boots from disk image to the desktop and launches the
game; frame checksums compared. **D083 Branch prediction**: BHT + BTB,
measured against D021 benchmarks.

## M10: Integration (D084-D090)

**D084 Synthesis check**: Yosys generic synthesis of the SoC in CI,
area report tracked. **D085 Timing-oriented cleanup** of critical
paths reported by synthesis. **D086 Self-hosting**: tas, tld and tc
built by tc run on Tessera and rebuild a user program. **D087
Programmer's reference** in `docs/`. **D088 Release engineering**: disk
image build, versioned artefacts. **D089 Bug triage and fixes**. **D090
v0.1**.
