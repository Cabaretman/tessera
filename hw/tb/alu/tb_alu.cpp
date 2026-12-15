// ts_alu: randomised comparison against a C++ reference.

#include "Vdut.h"
#include "rv32.h"
#include "tb.h"

using namespace rv32;

static uint32_t ref_alu(uint32_t op, uint32_t a, uint32_t b) {
  const unsigned sh = b & 31;
  switch (op) {
  case ALU_ADD:
    return a + b;
  case ALU_SUB:
    return a - b;
  case ALU_SLL:
    return a << sh;
  case ALU_SLT:
    return static_cast<int32_t>(a) < static_cast<int32_t>(b);
  case ALU_SLTU:
    return a < b;
  case ALU_XOR:
    return a ^ b;
  case ALU_SRL:
    return a >> sh;
  case ALU_SRA:
    return static_cast<uint32_t>(static_cast<int32_t>(a) >> sh);
  case ALU_OR:
    return a | b;
  case ALU_AND:
    return a & b;
  default:
    return 0;
  }
}

static const char *const op_names[ALU_NUM_OPS] = {
    "add", "sub", "sll", "slt", "sltu", "xor", "srl", "sra", "or", "and"};

int main(int argc, char **argv) {
  tb::Test t("alu", argc, argv);
  Vdut dut;

  auto run = [&](uint32_t op, uint32_t a, uint32_t b) {
    dut.op_i = op;
    dut.a_i = a;
    dut.b_i = b;
    dut.eval();
    const uint32_t exp = ref_alu(op, a, b);
    t.check(dut.y_o == exp, "%s 0x%08x, 0x%08x: got 0x%08x expected 0x%08x",
            op_names[op], a, b, dut.y_o, exp);
  };

  // Exhaustive shift amounts for each shift op on a few patterns.
  const uint32_t patterns[] = {0x80000001u, 0xffffffffu, 0x12345678u, 1u};
  for (uint32_t op : {ALU_SLL, ALU_SRL, ALU_SRA})
    for (uint32_t p : patterns)
      for (uint32_t sh = 0; sh < 64; ++sh)
        run(op, p, sh | (sh & 32 ? 0x400u : 0)); // upper bits ignored

  for (int i = 0; i < 200000; ++i)
    run(t.below(ALU_NUM_OPS), t.operand(), t.operand());

  return t.finish();
}
