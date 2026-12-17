tessera
=======

A RISC-V computer, starting from the CPU. The end goal is a machine that
boots its own kernel to a desktop, with programs built by my own
assembler and C compiler. Everything runs in Verilator for now; no FPGA
yet.

What exists today is the start of the core: a five-stage pipeline built
from a decoder, ALU, register file, immediate generator and branch unit,
each with a randomised testbench against a C++ model. The pipeline has
no hazard handling yet, so code for it has to be padded with NOPs; its
testbench runs random NOP-padded programs and compares the results with
tsim, a plain C simulator for RV32I. There is also one small assembly
test program per RV32I instruction, which pass on tsim and will run on
the pipeline once it handles hazards.

Building
--------

You need Verilator (CI uses 5.020), a C++17 compiler, and a RISC-V
cross GCC for the test programs (riscv64-unknown-elf-gcc; Debian and
Ubuntu package it as gcc-riscv64-unknown-elf). Set RISCV_PREFIX if
yours has another name.

    make lint
    make test
    make test-core       # or alu, regfile, immgen, branch, decoder, tsim, isa

tsim takes a statically linked rv32i ELF:

    make tsim
    build/tsim/tsim --trace prog.elf

The program ends the run by writing its exit status to 0x10004000.

Tests run with seed 1 unless TB_SEED is set.

Layout
------

    hw/rtl/core   the CPU
    hw/tb         testbenches
    sim/tsim      reference simulator
    sw/tests      bare-metal test programs
    docs          design notes, roadmap, status

docs/design.md is the plan for the whole system (RV32IMA, M/S/U modes,
Sv32, five-stage pipeline, caches, bus, memory map, devices). It is
well ahead of the code. docs/status.md has where things actually stand.
