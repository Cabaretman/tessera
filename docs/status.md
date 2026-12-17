# Status

Last completed increment: D004
Next increment: D005 (hazards and control flow)

## Current state

ts_core wires the datapath units into a five-stage pipeline with
synchronous instruction and data ports. It has no hazard handling: a
consumer must be at least three instructions after its producer, and
the two instructions after a taken branch or jump still execute. CSR
and system instructions are no-ops, and there are no traps.

tsim runs RV32I ELF executables built by GCC, and every RV32I
instruction has a directed test program that passes on it. The ISA
tests do not run on the core yet; they need D005.

| Unit         | File                         | Testbench            |
|--------------|------------------------------|----------------------|
| package      | hw/rtl/core/ts_pkg.sv        | -                    |
| ALU          | hw/rtl/core/ts_alu.sv        | hw/tb/alu            |
| register file| hw/rtl/core/ts_regfile.sv    | hw/tb/regfile        |
| immediates   | hw/rtl/core/ts_immgen.sv     | hw/tb/immgen         |
| branch       | hw/rtl/core/ts_branch.sv     | hw/tb/branch         |
| decoder      | hw/rtl/core/ts_decoder.sv    | hw/tb/decoder        |
| core         | hw/rtl/core/ts_core.sv       | hw/tb/core           |

Decoder coverage: RV32I, Zicsr, Zifencei, ECALL/EBREAK/MRET/WFI. M and A
encodings decode as illegal.

tsim (sim/tsim): RV32I, flat ROM + DRAM, system controller EXIT
register, ELF32 loader, --trace. Exceptions stop the run (exit status
3); there is no trap delivery and no CSR support yet. FENCE and FENCE.I
are no-ops.

ISA tests (sw/tests): crt0, a linker script for DRAM at 0x8000_0000 and
a macro header. One program per instruction under sw/tests/rv32i, 38 in
all, about 900 numbered cases. A failing case reports its number through
EXIT. `make test-isa` runs them on tsim; the RTL core will run the same
ELFs from D005 on. The *_BYPASS cases cover forwarding distances 0-2 and
only mean something once the pipeline exists.

## Log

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
