# Tessera top-level build.
#
#   make lint     Verilator lint of all RTL, warnings are errors
#   make test     build and run all unit testbenches and simulator tests
#   make tsim     build the reference simulator
#   make isa      build the bare-metal ISA tests (needs a RISC-V GCC)
#   make clean    remove the build directory
#
# TB_SEED=<n> overrides the default testbench seed.
# RISCV_PREFIX selects the cross toolchain (default riscv64-unknown-elf-).

BUILD     ?= build
VERILATOR ?= verilator
JOBS      ?= $(shell nproc 2>/dev/null || echo 4)

.PHONY: all lint test clean
all: lint test

include sim/sim.mk
include hw/hw.mk
include sw/tests/tests.mk
include sim/cosim/cosim.mk
include tools/tgen/tgen.mk

test: test-hw test-tsim test-isa test-cosim test-random

clean:
	rm -rf -- ./build
