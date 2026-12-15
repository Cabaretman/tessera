tessera
=======

A RISC-V computer, starting from the CPU. The end goal is a machine that
boots its own kernel to a desktop, with programs built by my own
assembler and C compiler. Everything runs in Verilator for now; no FPGA
yet.

What exists today is the start of the core: decoder, ALU, register file,
immediate generator and branch unit, each with a randomised testbench
against a C++ model, plus tsim, a plain C simulator for RV32I that the
pipeline will be checked against once it exists. Next up is a set of
bare-metal tests for it.

Building
--------

You need Verilator (CI uses 5.020) and a C++17 compiler.

    make lint
    make test
    make test-decoder    # or alu, regfile, immgen, branch, tsim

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
    docs          design notes, roadmap, status

docs/design.md is the plan for the whole system (RV32IMA, M/S/U modes,
Sv32, five-stage pipeline, caches, bus, memory map, devices). It is
well ahead of the code. docs/status.md has where things actually stand.
