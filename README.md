tessera
=======

A RISC-V computer, starting from the CPU. The end goal is a machine that
boots its own kernel to a desktop, with programs built by my own
assembler and C compiler. Everything runs in Verilator for now; no FPGA
yet.

What exists today is the start of the core: a five-stage RV32IM pipeline
with forwarding, a load-use stall, branch flushes, the machine-mode
CSRs, precise exceptions and interrupts, built from a decoder, ALU, multiplier, divider, CSR file, register
file, immediate generator and branch unit. Each unit has a randomised
testbench against a C++ model.

The core is checked against tsim, a plain C simulator for the same ISA.
cosim runs a program on both at once and compares every instruction the
core retires or traps on, so a bug shows up at the first instruction it
affects. There is a small assembly test program per instruction, CSR,
exception and interrupt, and all of them pass this way, as do 200 random programs
from tools/tgen on every run.

Building
--------

You need Verilator (CI uses 5.020), a C++17 compiler, Python 3, and a
RISC-V cross GCC for the test programs (riscv64-unknown-elf-gcc; Debian and
Ubuntu package it as gcc-riscv64-unknown-elf). Set RISCV_PREFIX if
yours has another name.

    make lint
    make test
    make test-core       # or alu, regfile, immgen, branch, decoder, mul, div,
                         # div8, csr, tsim,
                         # isa, cosim, random

tsim takes a statically linked RV32IM ELF:

    make tsim
    build/tsim/tsim --trace prog.elf

The program ends the run by writing its exit status to 0x10004000.
cosim takes the same ELF and runs it on the RTL core in lockstep:

    make cosim
    build/cosim/cosim --trace prog.elf

The random batch is seeded from TB_SEED like the testbenches. A failing
program is left in build/sw/random/ as assembly next to its ELF, with
its seed in the first line, so it can be rerun on its own.

Tests run with seed 1 unless TB_SEED is set.

Layout
------

    hw/rtl/core   the CPU
    hw/tb         testbenches
    sim/tsim      reference simulator
    sim/cosim     core against tsim, instruction by instruction
    sw/tests      bare-metal test programs
    tools/tgen    random test program generator
    docs          design notes, roadmap, status

docs/design.md is the plan for the whole system (RV32IMA, M/S/U modes,
Sv32, five-stage pipeline, caches, bus, memory map, devices). It is
well ahead of the code. docs/status.md has where things actually stand.
