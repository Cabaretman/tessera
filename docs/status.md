# Status

Last completed increment: D002
Next increment: D003 (bare-metal test infrastructure)

## Current state

Core datapath units exist and are verified in isolation. tsim runs
RV32I ELF executables built by GCC. There is no pipeline and no
software in the tree yet.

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

tsim (sim/tsim): RV32I, flat ROM + DRAM, system controller EXIT
register, ELF32 loader, --trace. Exceptions stop the run (exit status
3); there is no trap delivery and no CSR support yet. FENCE and FENCE.I
are no-ops.

Note for D003: GCC's default linker script page-aligns the first
segment below the link address, which the loader rejects. Link with a
proper script (or -Wl,-N) so segments start at the requested address.

## Log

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
