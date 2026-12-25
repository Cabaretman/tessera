# Status

Last completed increment: D012
Next increment: D013 (atomics)

## Current state

ts_core wires the datapath units into a five-stage pipeline with
synchronous instruction and data ports. EX forwards from MEM and WB, a
load followed by a dependent instruction stalls one cycle, JAL
redirects from ID with one bubble, and taken branches, JALR and FENCE.I
redirect from EX with two. MUL, MULH, MULHSU and MULHU run on a
two-stage multiplier across EX and MEM; a dependent instruction right
behind one stalls a cycle, as after a load. DIV, DIVU, REM and REMU run
on an iterative divider that holds EX for 33 cycles, or one for
division by zero and signed overflow. CSR instructions read and write
ts_csr from WB, so they stall a dependent instruction right behind them
as a load does. Only M-mode exists, so the CSRs that come with S and U
modes are absent.

Exceptions are precise and taken in WB: illegal instructions and CSR
accesses, ECALL, EBREAK, misaligned loads and stores, and jumps or taken
branches to a misaligned target. MRET returns from WB as well. A trap or
MRET flushes everything younger, a store in MEM and a divide in progress
included, and costs four bubbles. Synchronous exceptions always go to
the mtvec base. There are no access faults: the bus cannot report an
error.

Machine software, timer and external interrupts are taken in WB in
place of the instruction there, with priority MEI, MSI, MTI, and go to
base + 4 * code when mtvec is vectored. Loads and stores are not
interrupted in WB, since they have already been to the bus, and
neither is WFI, so mepc is the instruction after it. A WFI with no
interrupt enabled in mie pending sends fetch back to itself until one
is. In simulation the three lines come from the syscon IRQ register.

Each completed or trapping instruction is reported once on the rvfi_*
retirement port in WB.

tsim runs RV32IM ELF executables built by GCC and takes traps the same
way, and interrupts as soon as one is due. Access faults, any trap
while mtvec is still zero, and a WFI that nothing can wake end a run
instead (exit status 3). cosim (sim/cosim) runs an ELF on the core and
on tsim together and compares each retirement, traps included. tsim
takes an interrupt where the core does, once cosim has checked that it
is due on tsim's side too, and the core may not leave one due for more
than 32 instructions. cosim also checks that every store the core
sends to the bus belongs to the next instruction to retire.

tgen (tools/tgen) writes constrained-random programs, with traps, MRET
and interrupt lines among the blocks. `make test` runs a batch of 200 under cosim,
seeded from TB_SEED, so CI covers a fixed batch and a new one on every
push.

| Unit         | File                         | Testbench            |
|--------------|------------------------------|----------------------|
| package      | hw/rtl/core/ts_pkg.sv        | -                    |
| ALU          | hw/rtl/core/ts_alu.sv        | hw/tb/alu            |
| register file| hw/rtl/core/ts_regfile.sv    | hw/tb/regfile        |
| immediates   | hw/rtl/core/ts_immgen.sv     | hw/tb/immgen         |
| branch       | hw/rtl/core/ts_branch.sv     | hw/tb/branch         |
| decoder      | hw/rtl/core/ts_decoder.sv    | hw/tb/decoder        |
| multiplier   | hw/rtl/core/ts_mul.sv        | hw/tb/mul            |
| divider      | hw/rtl/core/ts_div.sv        | hw/tb/div (div, div8)|
| CSR file     | hw/rtl/core/ts_csr.sv        | hw/tb/csr            |
| core         | hw/rtl/core/ts_core.sv       | hw/tb/core           |

Decoder coverage: RV32I, M, Zicsr, Zifencei, ECALL/EBREAK/MRET/WFI. A
encodings decode as illegal.

tsim (sim/tsim): RV32IM, the same machine-mode CSRs and trap rules,
flat ROM + DRAM, system controller EXIT register, ELF32 loader,
--trace. FENCE and FENCE.I are no-ops.

ISA tests (sw/tests): crt0 with a shared trap handler, a linker script
for DRAM at 0x8000_0000 and a macro header. Suites rv32i (one program
per instruction), rv32m, zicsr, trap and irq, 65 programs in all. A failing
case reports its number through EXIT. `make test-isa` runs them on
tsim, `make test-cosim` on the core in lockstep.

## Log

### 2026-12-25 D012

- ts_core: interrupts taken in WB in place of the instruction there,
  except a load, a store or WFI. The interrupted instruction does not
  touch the CSRs and becomes mepc; vectored mtvec adds 4 * code. WFI
  with nothing enabled pending flushes and refetches itself, and is
  reported once, when it completes. New retirement output rvfi_intr_o.
- ts_csr: irq_wake_o (pending and enabled in mie), irq_take_o (also
  MIE) and irq_code_o (MEI, MSI, MTI), checked by its testbench.
- tsim: syscon IRQ register drives the three lines. hart_irq() picks
  the interrupt that is due, hart_interrupt() takes it; WFI returns
  HART_WFI until something enabled is pending. tsim stops on a WFI that
  nothing can wake.
- cosim drives the core's lines from its own syscon, has tsim take an
  interrupt where the core does after checking it is due there, rejects
  an interrupt taken on WFI, and allows the core 32 instructions to
  take one that is due.
- sw/tests/irq: lines and mip, each line, the mie and MIE gates,
  priority, the handler's mstatus, interrupts inside loops and around
  memory, multiply and divide; WFI wake-up with MIE clear and set;
  vectored mtvec. Core testbench: WFI woken by the harness 300 cycles
  later must wait, retire once and be followed by the interrupt. tgen
  raises, lowers and enables lines; a batch of 200 takes about 1250
  interrupts.
- Checked: interrupting loads and stores, WFI or CSR writes, ignoring
  MIE, wrong priority, wrong vector, counting an interrupted
  instruction, writing tval, and WFI not waiting or being reported
  while it waits each fail directed tests, random programs or the core
  testbench. Not gating MRET with an interrupt is equivalent, since the
  trap wins in ts_csr anyway.

### 2026-12-24 D011

- ts_core: exceptions are marked where they are found (ID for illegal
  instructions, ECALL, EBREAK and a misaligned JAL; EX for misaligned
  branch and JALR targets and misaligned loads and stores; WB for an
  illegal CSR access) and taken in WB. A marked instruction does not
  redirect, reach the data port or write rd. tval is rebuilt in WB from
  the instruction, its pc, its target or its address. MRET leaves from
  WB too. Either flushes all younger stages and kills the divider.
- ts_csr: trap entry (mepc, mcause, mtval, MIE into MPIE) and MRET;
  mtvec and mepc as outputs. ts_div: a kill input. Unit testbenches
  cover both, the CSR one with random traps and returns mixed into its
  accesses.
- tsim: hart_step takes the trap instead of stopping; retirement
  records carry a trap flag. MRET is implemented and WFI does nothing.
  The simulators stop on access faults and on traps with mtvec zero.
- cosim compares the trap flag, rejects misaligned fetch addresses,
  and checks that every store on the bus retires right after.
- sw/tests/trap: illegal encodings and CSR accesses, ECALL and EBREAK,
  misaligned loads, stores and jumps, MRET and mstatus stacking, and a
  matrix of seven trap kinds and MRET against seven victim instructions
  at distances 0-3, plus a divide killed mid-way. tgen adds trap
  blocks; a batch of 200 takes about 1800 traps.
- Checked: dropping any of the flushes, the divider kill, the rd write
  gate, the trap/redirect priority or the minstret gate fails trap
  programs under cosim; letting a misaligned jump redirect is caught
  by the fetch check. The store flush is caught by pipe.S and by 41 of
  200 random programs through the store check.

### 2026-12-23 D010

- ts_csr: mstatus, misa, mie, mtvec, mstatush, mcountinhibit,
  mscratch, mepc, mcause, mtval, mip, mcycle(h), minstret(h), the
  read-only cycle, time and instret aliases, the identification
  registers, and the performance counter and event blocks reading
  zero. WARL fields as listed at the top of the file; writes to
  read-only addresses and accesses to anything else are illegal.
  Counter writes take effect after the writing instruction, and
  mcountinhibit applies from the next cycle.
- CSR unit testbench against a C++ model: 1M random accesses biased to
  every implemented address and both sides of every existence
  boundary, with random counter, timer and interrupt inputs.
- ts_core: CSR instructions carry their operand to WB in the result
  register and access ts_csr there, which keeps minstret exact. Read
  data forwards from WB; the stall in ID covers a CSR read in EX. The
  core gained mtime and interrupt-line inputs; harnesses tie them to
  zero for now.
- tsim: the same CSRs and rules, with mcycle counting instructions.
  cosim takes the core's value for reads of mcycle, cycle and time.
- sw/tests/zicsr: one program per CSR or CSR group, eight in all,
  covering access semantics, WARL masks, read-zero registers, counter
  writes and carries, and mcountinhibit. Core hazard matrix has a CSR
  read as a producer; core random programs and tgen include CSR
  accesses.
- Checked: four ts_csr faults fail the unit test; dropping the CSR
  stall or miscounting minstret fails ISA programs under cosim and
  over half the random batch.

### 2026-12-22 D009

- ts_div: restoring radix-2 divider on operand magnitudes, one step
  per cycle, signs applied at the end. Division by zero and signed
  overflow load their defined results and finish in one cycle. A WIDTH
  parameter exists for testing only.
- Divider testbench built twice from one source: at 8 bits every
  operand pair of every operation, at 32 bits boundary pairs and 100k
  random divides. Both check the latency and that start is ignored
  while busy. Unit test builds can now pass Verilator parameters and
  share a C++ file.
- Decoder: DIV/DIVU/REM/REMU set ctrl.div and ctrl.div_op; the whole M
  extension now decodes.
- tsim: the four divides, with the special cases handled before C's
  undefined behaviour. Tested against shift-and-subtract division.
- ts_core: a divide in EX starts the divider with the forwarded
  operands and holds IF, ID and EX until it is done, with bubbles into
  MEM. The result leaves EX like an ALU result and forwards from MEM.
- sw/tests/rv32m: div, divu, rem, remu, including both special cases
  and every sign combination. Core hazard matrix has DIVU as a
  producer; core random programs and tgen include all four divides.
- Checked: divider faults (remainder sign, divide-by-zero quotient,
  restoring compare) fail the 8-bit sweep. Removing the MEM bubble,
  letting fetch run on, or letting EX advance during the divide each
  fail 4 of 46 ISA programs and all 200 random programs under cosim.
  The core testbench misses the MEM bubble because it only compares
  final state; the repeated retirements show up only in lockstep.

### 2026-12-21 D008

- ts_mul: 33x33 signed multiplier in two stages. EX registers four
  17x17 partial products, MEM adds them and picks the low or high word.
  Unit testbench against a 128-bit reference: every op on every pair of
  12 boundary values, then 1M random operations back to back.
- Decoder: MUL/MULH/MULHSU/MULHU set ctrl.mul and ctrl.mul_op; DIV and
  REM stay illegal. Decoder testbench and its legality predicate cover
  the new encodings.
- tsim: the four multiplies, tested against high words computed from
  the unsigned product with sign corrections rather than tsim's own
  64-bit signed arithmetic.
- ts_core: the product goes into WB from MEM and is forwarded from WB
  only; the load-use stall now covers a multiply in EX as well.
- sw/tests/rv32m: one directed program per multiply. ISA tests now
  build with -march=rv32im. Core testbench and tgen include the
  multiplies; the core hazard matrix has MUL as a producer.
- Checked: a wrong MULHSU in tsim and two multiplier faults are caught
  by the unit tests; removing the multiply stall fails the hazard
  tests, 4 of the 42 ISA programs under cosim, and 159 of 200 random
  programs.

### 2026-12-20 D007

- tools/tgen/tgen.py: random RV32I programs as assembly, linked with
  the ISA test crt0 and linker script. Each program draws its own
  profile from the seed: how many registers it uses (3 to 28), how
  strongly sources favour the last three destinations, and the mix of
  ALU, memory, branch, jump, loop and miscellaneous blocks. Memory
  traffic stays in a 2 KiB sandbox, with some addresses computed from
  data so that they pass through forwarding. Branches and jumps go
  forward, loops are counted on a reserved register, and JALR targets
  have bit 0 set at random. A self-modifying block patches a NOP into
  an ADDI and runs it after FENCE.I.
- `make test-random` (part of `make test`) generates RAND_COUNT
  programs, 200 by default, of about 400 instructions and runs them
  under cosim. A batch is cached under build/sw/random/ by seed, count
  and length.
- Faults that the batch was checked against, with the number of the
  200 programs that caught each: no MEM forwarding 200, no WB
  forwarding of rs2 195, no load-use stall 177, dead skid
  register 184, no kill after JAL 200, unforwarded store data 158,
  no FENCE.I redirect 188 (0 before the self-modifying block was
  added).

### 2026-12-19 D006

- ts_core: retirement port (rvfi_*) in WB with pc, instruction, next
  pc, register write and memory access, in the same shape as tsim's
  retirement record. Load data is reported before extension and store
  data before lane shifting, as tsim does.
- sim/cosim: Verilator harness that gives the core and tsim separate
  copies of tsim's bus model, loads the same ELF into both, places a
  two-instruction jump stub at the reset vector, and checks every
  retirement against one tsim step. The first difference stops the run
  with both records printed. `make test-cosim` runs the ISA suite this
  way and is part of `make test`.
- The ELF test runner in sw/tests/tests.mk is shared by test-isa and
  test-cosim.
- Checked by breaking SLTU in the ALU (reported at the first SLTU/SLTIU
  that differs, instruction 63 of sltu) and by removing the branch
  flush (reported at the first wrong-path instruction).

### 2026-12-18 D005

- ts_core: MEM/WB to EX forwarding (MEM wins), one-cycle load-use
  stall with a skid register for the held instruction word, JAL
  redirect in ID, branch/JALR/FENCE.I redirect in EX with flush of IF
  and ID. Store data and branch operands use the forwarded values.
- Core testbench no longer pads code with NOPs. Added hazard tests:
  producers ALU, LUI, load and JAL link against consumers rs1, rs2,
  store data, branch operand and load address, at distances 1-4, each
  with an expected value; and three back-to-back branches in all eight
  taken/not-taken combinations. Random programs are now unscheduled,
  draw most registers from x1-x6 so that dependencies are dense, and
  include JALR straight after the AUIPC that sets its base. 300
  programs of 300 instructions per run. Every directed program is also
  compared with tsim.
- tsim is seeded with the core's post-reset register values, so a
  program that reads a register before writing it still compares.
- Checked against injected faults: no MEM forwarding, no WB
  forwarding, no load-use stall, no flush on EX redirect, no kill
  after a JAL redirect, a dead skid register, unforwarded store data.
  All caught. Two terms turned out redundant and were left as
  documented (forwarding is blocked from a load in MEM) or removed
  (the JAL redirect's own check for an EX redirect).

### 2026-12-17 D004

- ts_core: IF/ID/EX/MEM/WB with the full control word carried to WB.
  Fetch and load data arrive one cycle after the request, as from an
  SRAM or a cache hit. Redirect from EX for taken branches, JAL and
  JALR, without flush. Byte enables and lane shifting for stores, lane
  selection and extension for loads in WB.
- Core testbench (hw/tb/core): a synchronous memory model and EXIT
  detection. Two directed programs with hand-checked results (ALU
  operations, a 30-iteration Fibonacci loop on a backward branch, every
  load width), then 200 random programs of 300 instructions each,
  NOP-padded, with loads, stores, forward branches, JAL and JALR. Each
  runs on the core and on tsim's hart, linked into the testbench, and
  all registers and the data region must match.
- Checked against injected faults: JALR bit 0, LH extension, SH byte
  enables, store lane shift, AUIPC base, branch sense, and the register
  file write bypass. All caught.

### 2026-12-16 D003

- sw/tests: start-up code that clears every register (the RTL register
  file has no reset), linker script, and test macros modelled on the
  usual riscv-tests layout.
- Directed tests for all RV32I instructions plus FENCE and FENCE.I,
  including x0 destinations, rd == rs, bypass distances, sign and zero
  extension, partial stores and self-modifying code after FENCE.I.
  Expected values were generated from a separate reference model.
- `make test-isa`, part of `make test`; CI installs
  gcc-riscv64-unknown-elf.
- Checked against injected tsim faults: signed and unsigned compare,
  shift amount masking, SRA/SRAI, JALR bit 0, BGEU, load sign
  extension. All caught.

### 2026-12-15 D002

- tsim: bus with ROM, DRAM and system controller; RV32I hart with
  retirement records in the shape of the planned RTL trace port; ELF32
  loader with input validation; command-line driver with --trace and
  an instruction limit.
- Unit tests: about 260k checks covering the bus map, every RV32I
  instruction against reference arithmetic, misaligned and access
  faults, a looped program, and the loader's rejection paths. Builds
  clean under GCC and Clang with -Wall -Wextra -Werror -pedantic.
- Checked end to end with GCC-built rv32i programs at -O0 and -O2.

### 2026-12-15 D001

- Tree layout, top-level Makefile (`lint`, `test`), CI on ubuntu-24.04
  with Verilator 5.020.
- `ts_pkg`, ALU, register file with same-cycle write bypass, immediate
  generator, branch unit, strict decoder.
- Randomised testbenches against C++ reference models; about 7M checks
  per run. Each testbench was confirmed to fail on an injected fault.
