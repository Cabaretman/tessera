# Status

Last completed increment: D001
Next increment: D002 (tsim: reference ISA simulator, RV32I)

## Current state

Core datapath units exist and are verified in isolation. There is no
pipeline, no simulator and no software yet.

| Unit         | File                         | Testbench            |
|--------------|------------------------------|----------------------|
| package      | hw/rtl/core/ts_pkg.sv        | -                    |
| ALU          | hw/rtl/core/ts_alu.sv        | hw/tb/alu            |
| register file| hw/rtl/core/ts_regfile.sv    | hw/tb/regfile        |
| immediates   | hw/rtl/core/ts_immgen.sv     | hw/tb/immgen         |
| branch       | hw/rtl/core/ts_branch.sv     | hw/tb/branch         |
| decoder      | hw/rtl/core/ts_decoder.sv    | hw/tb/decoder        |

Decoder coverage: RV32I, Zicsr, Zifencei, ECALL/EBREAK/MRET/WFI. M and A
encodings decode as illegal.

## Log

### 2026-12-15 D001

- Tree layout, top-level Makefile (`lint`, `test`), CI on ubuntu-24.04
  with Verilator 5.020.
- `ts_pkg`, ALU, register file with same-cycle write bypass, immediate
  generator, branch unit, strict decoder.
- Randomised testbenches against C++ reference models; about 7M checks
  per run. Each testbench was confirmed to fail on an injected fault.
