# Tessera

Tessera is a computer system designed from the gate level up: a 32-bit
RISC-V processor and system-on-chip in SystemVerilog, a reference
simulator, an assembler, linker and C compiler, a Unix-like kernel, and
a windowing desktop, all exercised in cycle-accurate simulation.

The system is under construction. See `docs/status.md` for what exists
today and `docs/roadmap.md` for the plan.

## Architecture

    +--------------------------------------------------------------+
    |  desktop, terminal, file manager, game                        |
    |  window server, widget toolkit, tgfx                          |
    |  libc, shell, utilities                                       |
    +--------------------------------------------------------------+
    |  kernel: Sv32 VM, processes, VFS, tfs, TTY, drivers           |
    +--------------------------------------------------------------+
    |  ts_soc                                                       |
    |   ts_core  RV32IMA, M/S/U, 5-stage in-order, Sv32 MMU         |
    |   L1 I$ / D$  8 KiB 2-way                                     |
    |   tbus crossbar                                               |
    |   CLINT  PLIC  UART  display  blitter  PS/2  block  audio     |
    +--------------------------------------------------------------+
    |  Verilator (tsys)            tsim reference model             |
    +--------------------------------------------------------------+

    toolchain: tas (assembler), tld (linker), tc (C compiler)

The full specification, including the pipeline, privileged
architecture, bus protocol and address map, is in `docs/design.md`.

## Building

Requirements:

- Verilator 5.020 or later
- a C++17 compiler
- GNU make

On Ubuntu 24.04:

    apt-get install verilator build-essential

Targets:

    make lint            lint all RTL with verilator -Wall
    make test            build and run all unit testbenches
    make test-<unit>     run one testbench (alu, regfile, immgen, ...)
    make clean

Testbenches use a fixed seed by default. To run with another:

    TB_SEED=1234 make test

## Layout

    hw/rtl/       SystemVerilog sources
    hw/tb/        Verilator testbenches
    docs/         design, roadmap, status
    sim/          simulators (planned)
    sw/           software (planned)
    tools/        toolchain (planned)

## Status

Core datapath units (ALU, register file, immediate generator, branch
unit, decoder) are implemented and verified against reference models.
The pipeline, simulator and software stack are next.
