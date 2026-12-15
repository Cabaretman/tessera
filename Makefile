# Tessera top-level build.
#
#   make lint     Verilator lint of all RTL, warnings are errors
#   make test     build and run all unit testbenches and simulator tests
#   make tsim     build the reference simulator
#   make clean    remove the build directory
#
# TB_SEED=<n> overrides the default testbench seed.

BUILD     ?= build
VERILATOR ?= verilator
JOBS      ?= $(shell nproc 2>/dev/null || echo 4)

.PHONY: all lint test clean
all: lint test

include hw/hw.mk
include sim/sim.mk

test: test-hw test-tsim

clean:
	rm -rf -- ./build
