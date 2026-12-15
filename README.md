tessera
=======

A RISC-V computer, starting from the CPU. The end goal is a machine that
boots its own kernel to a desktop, with programs built by my own
assembler and C compiler. Everything runs in Verilator for now; no FPGA
yet.

What exists today is the start of the core: decoder, ALU, register file,
immediate generator and branch unit, each with a randomised testbench
against a C++ model. There is no pipeline yet. Next up is a reference
simulator to check the pipeline against once it exists.

Building
--------

You need Verilator (CI uses 5.020) and a C++17 compiler.

    make lint
    make test
    make test-decoder    # or alu, regfile, immgen, branch

Tests run with seed 1 unless TB_SEED is set.

Layout
------

    hw/rtl/core   the CPU
    hw/tb         testbenches
    docs          design notes, roadmap, status

docs/design.md is the plan for the whole system (RV32IMA, M/S/U modes,
Sv32, five-stage pipeline, caches, bus, memory map, devices). It is
well ahead of the code. docs/status.md has where things actually stand.
