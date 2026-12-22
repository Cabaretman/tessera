#include "hart.h"

#include <string.h>

#define OPC_LUI      0x37u
#define OPC_AUIPC    0x17u
#define OPC_JAL      0x6fu
#define OPC_JALR     0x67u
#define OPC_BRANCH   0x63u
#define OPC_LOAD     0x03u
#define OPC_STORE    0x23u
#define OPC_OP_IMM   0x13u
#define OPC_OP       0x33u
#define OPC_MISC_MEM 0x0fu
#define OPC_SYSTEM   0x73u

#define INST_ECALL  0x00000073u
#define INST_EBREAK 0x00100073u

static inline uint32_t bits(uint32_t v, unsigned hi, unsigned lo)
{
	return (v >> lo) & (0xffffffffu >> (31 - (hi - lo)));
}

static inline uint32_t sext(uint32_t v, unsigned width)
{
	uint32_t m = 1u << (width - 1);

	return (v ^ m) - m;
}

static inline uint32_t imm_i(uint32_t i) { return sext(bits(i, 31, 20), 12); }

static inline uint32_t imm_s(uint32_t i)
{
	return sext(bits(i, 31, 25) << 5 | bits(i, 11, 7), 12);
}

static inline uint32_t imm_b(uint32_t i)
{
	return sext(bits(i, 31, 31) << 12 | bits(i, 7, 7) << 11 |
		    bits(i, 30, 25) << 5 | bits(i, 11, 8) << 1, 13);
}

static inline uint32_t imm_u(uint32_t i) { return i & 0xfffff000u; }

static inline uint32_t imm_j(uint32_t i)
{
	return sext(bits(i, 31, 31) << 20 | bits(i, 19, 12) << 12 |
		    bits(i, 20, 20) << 11 | bits(i, 30, 21) << 1, 21);
}

/* Arithmetic right shift without relying on implementation-defined >>. */
static inline uint32_t sra(uint32_t a, unsigned sh)
{
	if (sh == 0)
		return a;
	return (a >> sh) | ((a & 0x80000000u) ? ~(0xffffffffu >> sh) : 0);
}

static inline bool lt_s(uint32_t a, uint32_t b)
{
	return (a ^ 0x80000000u) < (b ^ 0x80000000u);
}

void hart_reset(struct hart *h, uint32_t pc)
{
	memset(h, 0, sizeof(*h));
	h->pc = pc;
	h->cause = EXC_NONE;
}

const char *exc_name(int cause)
{
	switch (cause) {
	case EXC_NONE: return "none";
	case EXC_INST_MISALIGNED: return "instruction address misaligned";
	case EXC_INST_ACCESS: return "instruction access fault";
	case EXC_ILLEGAL: return "illegal instruction";
	case EXC_BREAKPOINT: return "breakpoint";
	case EXC_LOAD_MISALIGNED: return "load address misaligned";
	case EXC_LOAD_ACCESS: return "load access fault";
	case EXC_STORE_MISALIGNED: return "store address misaligned";
	case EXC_STORE_ACCESS: return "store access fault";
	case EXC_ECALL_M: return "environment call from M-mode";
	default: return "unknown";
	}
}

static int raise(struct hart *h, int cause, uint32_t tval)
{
	h->cause = cause;
	h->tval = tval;
	return cause;
}

static uint32_t alu(uint32_t f3, bool alt, uint32_t a, uint32_t b)
{
	unsigned sh = b & 31;

	switch (f3) {
	case 0: return alt ? a - b : a + b;
	case 1: return a << sh;
	case 2: return lt_s(a, b);
	case 3: return a < b;
	case 4: return a ^ b;
	case 5: return alt ? sra(a, sh) : a >> sh;
	case 6: return a | b;
	default: return a & b;
	}
}

/*
 * MUL, MULH, MULHSU, MULHU by funct3. Every product of a 32-bit signed
 * or unsigned operand with a 32-bit unsigned one fits in 64 bits, so
 * the high word is exact in two's complement.
 */
static uint32_t mul(uint32_t f3, uint32_t a, uint32_t b)
{
	const int64_t sa = (int32_t)a, sb = (int32_t)b;

	switch (f3) {
	case 0: return a * b;
	case 1: return (uint32_t)((uint64_t)(sa * sb) >> 32);
	case 2: return (uint32_t)(((uint64_t)sa * b) >> 32);
	default: return (uint32_t)(((uint64_t)a * b) >> 32);
	}
}

/*
 * DIV, DIVU, REM, REMU by funct3. Division by zero and the one signed
 * overflow are defined by the specification and never trap; C leaves
 * both undefined, so they are handled before the operators are used.
 */
static uint32_t divide(uint32_t f3, uint32_t a, uint32_t b)
{
	const bool overflow = a == 0x80000000u && b == 0xffffffffu;

	switch (f3) {
	case 4:
		if (b == 0)
			return 0xffffffffu;
		if (overflow)
			return a;
		return (uint32_t)((int32_t)a / (int32_t)b);
	case 5:
		return b == 0 ? 0xffffffffu : a / b;
	case 6:
		if (b == 0)
			return a;
		if (overflow)
			return 0;
		return (uint32_t)((int32_t)a % (int32_t)b);
	default:
		return b == 0 ? a : a % b;
	}
}

static bool branch_taken(uint32_t f3, uint32_t a, uint32_t b)
{
	switch (f3) {
	case 0: return a == b;
	case 1: return a != b;
	case 4: return lt_s(a, b);
	case 5: return !lt_s(a, b);
	case 6: return a < b;
	default: return a >= b; /* 7; 2 and 3 rejected by the caller */
	}
}

int hart_step(struct hart *h, struct bus *b, struct retire *r)
{
	const uint32_t pc = h->pc;
	uint32_t inst;

	h->cause = EXC_NONE;
	if (bus_fetch(b, pc, &inst))
		return raise(h, EXC_INST_ACCESS, pc);

	const uint32_t opc = bits(inst, 6, 0);
	const unsigned rd = bits(inst, 11, 7);
	const uint32_t f3 = bits(inst, 14, 12);
	const uint32_t f7 = bits(inst, 31, 25);
	const uint32_t a = h->x[bits(inst, 19, 15)];
	const uint32_t c = h->x[bits(inst, 24, 20)];

	uint32_t next = pc + 4;
	bool wb = false;
	uint32_t val = 0;

	memset(r, 0, sizeof(*r));

	switch (opc) {
	case OPC_LUI:
		wb = true;
		val = imm_u(inst);
		break;

	case OPC_AUIPC:
		wb = true;
		val = pc + imm_u(inst);
		break;

	case OPC_JAL:
		next = pc + imm_j(inst);
		if (next & 3)
			return raise(h, EXC_INST_MISALIGNED, next);
		wb = true;
		val = pc + 4;
		break;

	case OPC_JALR:
		if (f3 != 0)
			return raise(h, EXC_ILLEGAL, inst);
		next = (a + imm_i(inst)) & ~1u;
		if (next & 3)
			return raise(h, EXC_INST_MISALIGNED, next);
		wb = true;
		val = pc + 4;
		break;

	case OPC_BRANCH:
		if (f3 == 2 || f3 == 3)
			return raise(h, EXC_ILLEGAL, inst);
		if (branch_taken(f3, a, c)) {
			next = pc + imm_b(inst);
			if (next & 3)
				return raise(h, EXC_INST_MISALIGNED, next);
		}
		break;

	case OPC_LOAD: {
		unsigned size;
		uint32_t addr = a + imm_i(inst), m;

		switch (f3) {
		case 0: case 4: size = 1; break;
		case 1: case 5: size = 2; break;
		case 2: size = 4; break;
		default: return raise(h, EXC_ILLEGAL, inst);
		}
		if (addr & (size - 1))
			return raise(h, EXC_LOAD_MISALIGNED, addr);
		if (bus_load(b, addr, size, &m))
			return raise(h, EXC_LOAD_ACCESS, addr);
		wb = true;
		val = (f3 & 4) ? m : (size == 4 ? m : sext(m, 8 * size));
		r->mem = true;
		r->mem_size = size;
		r->mem_addr = addr;
		r->mem_val = m;
		break;
	}

	case OPC_STORE: {
		uint32_t addr = a + imm_s(inst), v;
		unsigned size;

		if (f3 > 2)
			return raise(h, EXC_ILLEGAL, inst);
		size = 1u << f3;
		v = size == 4 ? c : c & ((1u << (8 * size)) - 1);
		if (addr & (size - 1))
			return raise(h, EXC_STORE_MISALIGNED, addr);
		if (bus_store(b, addr, size, v))
			return raise(h, EXC_STORE_ACCESS, addr);
		r->mem = true;
		r->mem_write = true;
		r->mem_size = size;
		r->mem_addr = addr;
		r->mem_val = v;
		break;
	}

	case OPC_OP_IMM: {
		bool alt = false;

		if (f3 == 1 && f7 != 0)
			return raise(h, EXC_ILLEGAL, inst);
		if (f3 == 5) {
			if (f7 != 0 && f7 != 0x20)
				return raise(h, EXC_ILLEGAL, inst);
			alt = f7 == 0x20;
		}
		wb = true;
		val = alu(f3, alt, a, imm_i(inst));
		break;
	}

	case OPC_OP:
		if (f7 == 0x01) {
			wb = true;
			val = f3 < 4 ? mul(f3, a, c) : divide(f3, a, c);
			break;
		}
		if (f7 != 0 && !(f7 == 0x20 && (f3 == 0 || f3 == 5)))
			return raise(h, EXC_ILLEGAL, inst);
		wb = true;
		val = alu(f3, f7 == 0x20, a, c);
		break;

	case OPC_MISC_MEM:
		/* FENCE and FENCE.I: a single in-order hart has nothing to do. */
		if (f3 > 1)
			return raise(h, EXC_ILLEGAL, inst);
		break;

	case OPC_SYSTEM:
		if (inst == INST_ECALL)
			return raise(h, EXC_ECALL_M, 0);
		if (inst == INST_EBREAK)
			return raise(h, EXC_BREAKPOINT, pc);
		/* CSRs, MRET and WFI arrive with the privileged model. */
		return raise(h, EXC_ILLEGAL, inst);

	default:
		return raise(h, EXC_ILLEGAL, inst);
	}

	if (wb && rd != 0) {
		h->x[rd] = val;
		r->rd = rd;
		r->rd_val = val;
	}
	r->pc = pc;
	r->inst = inst;
	r->next_pc = next;
	h->pc = next;
	h->instret++;
	return EXC_NONE;
}
