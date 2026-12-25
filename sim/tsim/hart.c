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
#define INST_MRET   0x30200073u
#define INST_WFI    0x10500073u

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

/* --- CSRs ----------------------------------------------------------- */

#define CSR_MSTATUS	0x300
#define CSR_MISA	0x301
#define CSR_MIE		0x304
#define CSR_MTVEC	0x305
#define CSR_MSTATUSH	0x310
#define CSR_MCOUNTINH	0x320
#define CSR_MSCRATCH	0x340
#define CSR_MEPC	0x341
#define CSR_MCAUSE	0x342
#define CSR_MTVAL	0x343
#define CSR_MIP		0x344
#define CSR_MCYCLE	0xb00
#define CSR_MINSTRET	0xb02
#define CSR_MCYCLEH	0xb80
#define CSR_MINSTRETH	0xb82
#define CSR_CYCLE	0xc00
#define CSR_TIME	0xc01
#define CSR_INSTRET	0xc02
#define CSR_CYCLEH	0xc80
#define CSR_TIMEH	0xc81
#define CSR_INSTRETH	0xc82

#define MISA_RV32IM	0x40001100u
#define MIP_MASK	0x00000888u	/* MSI, MTI, MEI */

/* Counters 3-31 that read zero: mhpmevent, mhpmcounter(h), hpmcounter(h). */
static bool csr_zero_block(uint32_t a)
{
	uint32_t hi = a >> 5;

	return (a & 31) >= 3 &&
	       (hi == 0x19 || hi == 0x58 || hi == 0x5c || hi == 0x60 ||
		hi == 0x64);
}

/* Returns false if the CSR does not exist. */
static bool csr_read(const struct hart *h, uint32_t a, uint32_t *v)
{
	const struct csrs *c = &h->csr;

	switch (a) {
	case CSR_MSTATUS:
		*v = (uint32_t)c->mie << 3 | (uint32_t)c->mpie << 7 | 0x1800u;
		return true;
	case CSR_MISA:		*v = MISA_RV32IM; return true;
	case CSR_MIE:		*v = c->mie_reg; return true;
	case CSR_MTVEC:		*v = c->mtvec; return true;
	case CSR_MSTATUSH:	*v = 0; return true;
	case CSR_MCOUNTINH:	*v = c->mcountinhibit; return true;
	case CSR_MSCRATCH:	*v = c->mscratch; return true;
	case CSR_MEPC:		*v = c->mepc; return true;
	case CSR_MCAUSE:	*v = c->mcause; return true;
	case CSR_MTVAL:		*v = c->mtval; return true;
	case CSR_MIP:		*v = h->mip & MIP_MASK; return true;
	case CSR_MCYCLE:
	case CSR_CYCLE:		*v = (uint32_t)c->mcycle; return true;
	case CSR_MCYCLEH:
	case CSR_CYCLEH:	*v = (uint32_t)(c->mcycle >> 32); return true;
	case CSR_MINSTRET:
	case CSR_INSTRET:	*v = (uint32_t)c->minstret; return true;
	case CSR_MINSTRETH:
	case CSR_INSTRETH:	*v = (uint32_t)(c->minstret >> 32); return true;
	case CSR_TIME:		*v = (uint32_t)h->mtime; return true;
	case CSR_TIMEH:		*v = (uint32_t)(h->mtime >> 32); return true;
	case 0xf11: case 0xf12: case 0xf13: case 0xf14: case 0xf15:
		*v = 0;
		return true;
	default:
		*v = 0;
		return csr_zero_block(a);
	}
}

/*
 * Apply a write that has already been checked. Sets *counter to 1 or 2
 * if mcycle or minstret was written, so that the caller skips its
 * increment for this instruction.
 */
static void csr_write(struct hart *h, uint32_t a, uint32_t v, int *counter)
{
	struct csrs *c = &h->csr;

	switch (a) {
	case CSR_MSTATUS:
		c->mie = (v >> 3) & 1;
		c->mpie = (v >> 7) & 1;
		break;
	case CSR_MIE:		c->mie_reg = v & MIP_MASK; break;
	case CSR_MTVEC:		c->mtvec = v & ~2u; break;
	case CSR_MCOUNTINH:	c->mcountinhibit = v & 5u; break;
	case CSR_MSCRATCH:	c->mscratch = v; break;
	case CSR_MEPC:		c->mepc = v & ~3u; break;
	case CSR_MCAUSE:	c->mcause = v; break;
	case CSR_MTVAL:		c->mtval = v; break;
	case CSR_MCYCLE:
		c->mcycle = (c->mcycle & ~0xffffffffull) | v;
		*counter = 1;
		break;
	case CSR_MCYCLEH:
		c->mcycle = (c->mcycle & 0xffffffffull) | (uint64_t)v << 32;
		*counter = 1;
		break;
	case CSR_MINSTRET:
		c->minstret = (c->minstret & ~0xffffffffull) | v;
		*counter = 2;
		break;
	case CSR_MINSTRETH:
		c->minstret = (c->minstret & 0xffffffffull) | (uint64_t)v << 32;
		*counter = 2;
		break;
	default:
		break;	/* read-only fields, or a CSR that reads zero */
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

/*
 * Execute one fetched instruction. Either commits it and fills *r, or
 * raises an exception and changes nothing.
 */
static int execute(struct hart *h, struct bus *b, struct retire *r,
		   uint32_t pc, uint32_t inst, int *counter_written)
{
	const uint32_t opc = bits(inst, 6, 0);
	const unsigned rd = bits(inst, 11, 7);
	const uint32_t f3 = bits(inst, 14, 12);
	const uint32_t f7 = bits(inst, 31, 25);
	const uint32_t a = h->x[bits(inst, 19, 15)];
	const uint32_t c = h->x[bits(inst, 24, 20)];

	uint32_t next = pc + 4;
	bool wb = false;
	uint32_t val = 0;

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

	case OPC_SYSTEM: {
		const uint32_t op = f3 & 3, src = bits(inst, 19, 15);
		const uint32_t operand = (f3 & 4) ? src : a;
		const uint32_t addr = bits(inst, 31, 20);
		bool we;
		uint32_t old;

		if (inst == INST_ECALL)
			return raise(h, EXC_ECALL_M, 0);
		if (inst == INST_EBREAK)
			return raise(h, EXC_BREAKPOINT, pc);
		if (inst == INST_MRET) {
			next = h->csr.mepc;
			h->csr.mie = h->csr.mpie;
			h->csr.mpie = true;
			break;
		}
		/* WFI completes once an enabled interrupt is pending, whether
		 * or not mstatus.MIE lets it be taken. */
		if (inst == INST_WFI) {
			if (!(h->mip & h->csr.mie_reg))
				return HART_WFI;
			break;
		}
		if (op == 0)
			return raise(h, EXC_ILLEGAL, inst);

		/* CSRRS/CSRRC with x0 or a zero immediate do not write. */
		we = op == 1 || src != 0;
		if (!csr_read(h, addr, &old) || (we && (addr >> 10) == 3))
			return raise(h, EXC_ILLEGAL, inst);
		if (we)
			csr_write(h, addr,
				  op == 1 ? operand :
				  op == 2 ? (old | operand) : (old & ~operand),
				  counter_written);
		wb = true;
		val = old;
		break;
	}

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
	return EXC_NONE;
}

/*
 * Take a trap with the given mcause: save the pc, cause and tval,
 * stack MIE into MPIE and continue at the mtvec base, or for an
 * interrupt with vectored mtvec at base + 4 * code.
 */
static void trap(struct hart *h, struct retire *r, uint32_t pc, uint32_t inst,
		 uint32_t cause, uint32_t tval)
{
	uint32_t target = h->csr.mtvec & ~3u;

	if ((h->csr.mtvec & 1) && (cause & 0x80000000u))
		target += 4 * (cause & 0x7fffffffu);
	h->csr.mepc = pc;
	h->csr.mcause = cause;
	h->csr.mtval = tval;
	h->csr.mpie = h->csr.mie;
	h->csr.mie = false;
	h->pc = target;

	r->pc = pc;
	r->inst = inst;
	r->next_pc = h->pc;
	r->trap = true;
}

int hart_step(struct hart *h, struct bus *b, struct retire *r)
{
	const uint32_t pc = h->pc;
	const uint32_t inhibit = h->csr.mcountinhibit;
	int counter_written = 0;
	uint32_t inst = 0;

	memset(r, 0, sizeof(*r));
	h->cause = EXC_NONE;
	if (bus_fetch(b, pc, &inst)) {
		inst = 0;
		raise(h, EXC_INST_ACCESS, pc);
	} else if (execute(h, b, r, pc, inst, &counter_written) == HART_WFI) {
		return HART_WFI;
	}
	if (h->cause != EXC_NONE)
		trap(h, r, pc, inst, (uint32_t)h->cause, h->tval);
	h->instret++;

	/*
	 * Counters advance after the instruction, by mcountinhibit as it was
	 * before it, and not at all if the instruction wrote them. A trapping
	 * instruction does not retire, so minstret stays.
	 */
	if (counter_written != 1 && !(inhibit & 1))
		h->csr.mcycle++;
	if (h->cause == EXC_NONE && counter_written != 2 && !(inhibit & 4))
		h->csr.minstret++;
	return h->cause;
}

int hart_irq(const struct hart *h)
{
	static const int order[] = { IRQ_MEI, IRQ_MSI, IRQ_MTI };
	const uint32_t due = h->mip & h->csr.mie_reg;

	if (!h->csr.mie)
		return -1;
	for (unsigned i = 0; i < 3; i++)
		if (due & (1u << order[i]))
			return order[i];
	return -1;
}

void hart_interrupt(struct hart *h, struct bus *b, struct retire *r, int irq)
{
	const uint32_t pc = h->pc;
	uint32_t inst;

	memset(r, 0, sizeof(*r));
	if (bus_fetch(b, pc, &inst))
		inst = 0;
	trap(h, r, pc, inst, 0x80000000u | (uint32_t)irq, 0);
	h->instret++;
	if (!(h->csr.mcountinhibit & 1))
		h->csr.mcycle++;
}

bool hart_trap_fatal(const struct hart *h, int cause)
{
	switch (cause) {
	case EXC_NONE:
		return false;
	case EXC_INST_ACCESS:
	case EXC_LOAD_ACCESS:
	case EXC_STORE_ACCESS:
		return true;
	default:
		return (h->csr.mtvec & ~3u) == 0;
	}
}
