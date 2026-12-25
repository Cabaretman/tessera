/*
 * tsim unit tests: bus, hart and ELF loader.
 *
 * Instructions are produced with tests/enc.h and expected results come
 * from reference arithmetic written here, independently of hart.c.
 */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../bus.h"
#include "../elf.h"
#include "../hart.h"
#include "enc.h"

static unsigned checks, failures;

#define CHECK(cond, ...)						\
	do {								\
		checks++;						\
		if (!(cond)) {						\
			if (++failures <= 20) {				\
				printf("%s:%d: FAIL: ", __FILE__, __LINE__); \
				printf(__VA_ARGS__);			\
				printf("\n");				\
			}						\
		}							\
	} while (0)

#define CHECK_EQ(got, exp, what)					\
	CHECK((got) == (exp), "%s: got 0x%08" PRIx32 " expected 0x%08" PRIx32, \
	      (what), (uint32_t)(got), (uint32_t)(exp))

/* xorshift64*, deterministic across hosts. */
static uint64_t rng_state = 0x9e3779b97f4a7c15ull;

static uint32_t rnd(void)
{
	rng_state ^= rng_state >> 12;
	rng_state ^= rng_state << 25;
	rng_state ^= rng_state >> 27;
	return (uint32_t)((rng_state * 0x2545f4914f6cdd1dull) >> 32);
}

static uint32_t operand(void)
{
	static const uint32_t edges[] = {
		0, 1, 2, 31, 32, 0x7ffffffe, 0x7fffffff, 0x80000000,
		0x80000001, 0xfffffffe, 0xffffffff, 0xffff, 0xffff0000,
	};
	switch (rnd() % 4) {
	case 0: return edges[rnd() % (sizeof(edges) / sizeof(edges[0]))];
	case 1: return rnd() & 0xff;
	default: return rnd();
	}
}

static struct bus bus;
static struct hart hart;
static struct retire ret;

static void wr32(uint32_t addr, uint32_t v)
{
	uint8_t *p = bus_ptr(&bus, addr, 4);

	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16);
	p[3] = (uint8_t)(v >> 24);
}

/* Execute one instruction placed at DRAM_BASE with the given x1/x2. */
static int exec1(uint32_t inst, uint32_t x1, uint32_t x2)
{
	hart_reset(&hart, DRAM_BASE);
	hart.x[1] = x1;
	hart.x[2] = x2;
	wr32(DRAM_BASE, inst);
	return hart_step(&hart, &bus, &ret);
}

static int32_t s32(uint32_t v)
{
	return v & 0x80000000u ? -(int32_t)(~v) - 1 : (int32_t)v;
}

static uint32_t ref_op(unsigned f3, int alt, uint32_t a, uint32_t b)
{
	unsigned sh = b & 31;

	switch (f3) {
	case 0: return alt ? a - b : a + b;
	case 1: return a << sh;
	case 2: return s32(a) < s32(b);
	case 3: return a < b;
	case 4: return a ^ b;
	case 5: return alt && (a & 0x80000000u) ? ~(~a >> sh) : a >> sh;
	case 6: return a | b;
	default: return a & b;
	}
}

static void test_bus(void)
{
	uint32_t v;

	CHECK(bus_store(&bus, DRAM_BASE + 0x100, 4, 0x11223344) == 0, "dram sw");
	CHECK(bus_load(&bus, DRAM_BASE + 0x100, 1, &v) == 0 && v == 0x44,
	      "little-endian byte 0");
	CHECK(bus_load(&bus, DRAM_BASE + 0x102, 2, &v) == 0 && v == 0x1122,
	      "little-endian half 1");
	CHECK(bus_load(&bus, DRAM_BASE + bus.dram_size - 4, 4, &v) == 0,
	      "last DRAM word");
	CHECK(bus_load(&bus, DRAM_BASE + bus.dram_size, 4, &v) != 0,
	      "past end of DRAM faults");
	CHECK(bus_load(&bus, ROM_BASE, 4, &v) == 0, "ROM readable");
	CHECK(bus_store(&bus, ROM_BASE, 4, 0) != 0, "ROM not writable");
	CHECK(bus_load(&bus, 0, 4, &v) != 0, "address 0 unmapped");
	CHECK(bus_load(&bus, ROM_BASE - 4, 4, &v) != 0, "below ROM unmapped");
	CHECK(bus_fetch(&bus, SYSCON_BASE, &v) != 0, "no fetch from MMIO");
	CHECK(bus_store(&bus, SYSCON_BASE, 1, 0) != 0, "byte MMIO store faults");
	CHECK(bus_store(&bus, SYSCON_BASE + 4, 4, 0) != 0,
	      "unknown syscon register faults");
	CHECK(!bus.syscon.exited, "no exit yet");
	CHECK(bus_store(&bus, SYSCON_BASE + SYSCON_EXIT, 4, 7) == 0 &&
	      bus.syscon.exited && bus.syscon.exit_code == 7, "syscon exit");
	bus.syscon.exited = false;
}

/*
 * High words from the unsigned product with the usual corrections for
 * negative operands, as opposed to the hart's 64-bit signed arithmetic.
 */
static uint32_t ref_mul(unsigned f3, uint32_t a, uint32_t b)
{
	uint32_t hu = (uint32_t)(((uint64_t)a * b) >> 32);

	switch (f3) {
	case 0: return a * b;
	case 1: return hu - ((a >> 31) ? b : 0) - ((b >> 31) ? a : 0);
	case 2: return hu - ((a >> 31) ? b : 0);
	default: return hu;
	}
}

static void test_mul(void)
{
	static const uint32_t edges[] = {
		0, 1, 2, 0xffff, 0x10000, 0x7fffffff, 0x80000000,
		0x80000001, 0xfffffffe, 0xffffffff,
	};
	const unsigned ne = sizeof(edges) / sizeof(edges[0]);

	for (unsigned f3 = 0; f3 < 4; f3++)
		for (unsigned i = 0; i < ne * ne + 20000; i++) {
			uint32_t a = i < ne * ne ? edges[i / ne] : operand();
			uint32_t b = i < ne * ne ? edges[i % ne] : operand();
			uint32_t exp = ref_mul(f3, a, b);

			CHECK(exec1(enc_r(0x33, 3, f3, 1, 2, 0x01), a, b) ==
			      EXC_NONE, "mul f3=%u", f3);
			CHECK(hart.x[3] == exp,
			      "mul f3=%u a=%08" PRIx32 " b=%08" PRIx32
			      ": got %08" PRIx32 " expected %08" PRIx32,
			      f3, a, b, hart.x[3], exp);
		}
}

/*
 * Shift-and-subtract division on magnitudes, with the signs and the
 * specification's special cases applied afterwards.
 */
static uint32_t ref_div(unsigned f3, uint32_t a, uint32_t b)
{
	const bool sgn = f3 == 4 || f3 == 6, rem = f3 >= 6;
	const bool an = sgn && (a >> 31), bn = sgn && (b >> 31);
	uint32_t ma = an ? 0u - a : a, mb = bn ? 0u - b : b;
	uint64_t r = 0;
	uint32_t q = 0;

	if (b == 0)
		return rem ? a : 0xffffffffu;
	for (int i = 31; i >= 0; i--) {
		r = (r << 1) | ((ma >> i) & 1);
		q <<= 1;
		if (r >= mb) {
			r -= mb;
			q |= 1;
		}
	}
	/* The signed overflow case falls out of this with q = 2^31. */
	if (rem)
		return an ? 0u - (uint32_t)r : (uint32_t)r;
	return (an != bn) ? 0u - q : q;
}

static void test_div(void)
{
	static const uint32_t edges[] = {
		0, 1, 2, 3, 7, 0xffff, 0x10000, 0x7fffffff, 0x80000000,
		0x80000001, 0xfffffffe, 0xffffffff,
	};
	const unsigned ne = sizeof(edges) / sizeof(edges[0]);

	for (unsigned f3 = 4; f3 < 8; f3++)
		for (unsigned i = 0; i < ne * ne + 20000; i++) {
			uint32_t a = i < ne * ne ? edges[i / ne] : operand();
			uint32_t b = i < ne * ne ? edges[i % ne] : operand();

			/* Small divisors give long quotients. */
			if (i >= ne * ne && (rnd() & 3) == 0)
				b &= 0xff;
			uint32_t exp = ref_div(f3, a, b);
			CHECK(exec1(enc_r(0x33, 3, f3, 1, 2, 0x01), a, b) ==
			      EXC_NONE, "div f3=%u", f3);
			CHECK(hart.x[3] == exp,
			      "div f3=%u a=%08" PRIx32 " b=%08" PRIx32
			      ": got %08" PRIx32 " expected %08" PRIx32,
			      f3, a, b, hart.x[3], exp);
		}
}

static void test_alu(void)
{
	static const struct { unsigned f3, f7; } rops[] = {
		{0, 0}, {0, 0x20}, {1, 0}, {2, 0}, {3, 0},
		{4, 0}, {5, 0}, {5, 0x20}, {6, 0}, {7, 0},
	};

	for (int n = 0; n < 50000; n++) {
		uint32_t a = operand(), b = operand();
		unsigned k = rnd() % 10, f3 = rops[k].f3, f7 = rops[k].f7;
		uint32_t exp = ref_op(f3, f7 == 0x20, a, b);

		CHECK(exec1(enc_r(0x33, 3, f3, 1, 2, f7), a, b) == EXC_NONE,
		      "op f3=%u f7=%#x", f3, f7);
		CHECK(hart.x[3] == exp,
		      "op f3=%u f7=%#x a=%08" PRIx32 " b=%08" PRIx32
		      ": got %08" PRIx32 " expected %08" PRIx32,
		      f3, f7, a, b, hart.x[3], exp);
		CHECK(ret.rd == 3 && ret.rd_val == exp && ret.next_pc == DRAM_BASE + 4,
		      "op retirement record");

		/* Immediate form. SUB has none; shifts take a 5-bit shamt. */
		if (f3 == 0 && f7 == 0x20)
			continue;
		uint32_t imm = rnd() & 0xfff;
		if (f3 == 1 || f3 == 5)
			imm = (imm & 31) | (f7 == 0x20 ? 0x400 : 0);
		uint32_t simm = imm & 0x800 ? imm | 0xfffff000u : imm;
		exp = ref_op(f3, f7 == 0x20, a, simm);
		CHECK(exec1(enc_i(0x13, 3, f3, 1, imm), a, 0) == EXC_NONE,
		      "op-imm f3=%u", f3);
		CHECK(hart.x[3] == exp,
		      "op-imm f3=%u a=%08" PRIx32 " imm=%03" PRIx32
		      ": got %08" PRIx32 " expected %08" PRIx32,
		      f3, a, imm, hart.x[3], exp);
	}

	CHECK(exec1(enc_r(0x33, 3, 1, 1, 2, 0x20), 1, 2) == EXC_ILLEGAL,
	      "funct7 0x20 with SLL");
	CHECK(exec1(enc_i(0x13, 3, 1, 1, 0x400), 1, 0) == EXC_ILLEGAL,
	      "SLLI with funct7 0x20");
	CHECK(exec1(enc_i(0x13, 3, 5, 1, 0x200), 1, 0) == EXC_ILLEGAL,
	      "SRLI with funct7 0x10");
}

static void test_upper(void)
{
	uint32_t imm = 0xabcde000;

	exec1(LUI(5, imm), 0, 0);
	CHECK_EQ(hart.x[5], imm, "lui");
	exec1(AUIPC(5, imm), 0, 0);
	CHECK_EQ(hart.x[5], DRAM_BASE + imm, "auipc");
	exec1(ADDI(0, 1, 5), 100, 0);
	CHECK_EQ(hart.x[0], 0, "x0 ignores writes");
	CHECK(ret.rd == 0, "x0 write not reported");
}

static void test_jumps(void)
{
	exec1(JAL(1, 0x800), 0, 0);
	CHECK_EQ(hart.pc, DRAM_BASE + 0x800, "jal target");
	CHECK_EQ(hart.x[1], DRAM_BASE + 4, "jal link");

	exec1(JAL(1, -8), 0, 0);
	CHECK_EQ(hart.pc, DRAM_BASE - 8, "jal backwards");

	exec1(JALR(3, 1, 0x11), DRAM_BASE + 0x100, 0);
	CHECK_EQ(hart.pc, DRAM_BASE + 0x110, "jalr clears bit 0");
	CHECK_EQ(hart.x[3], DRAM_BASE + 4, "jalr link");

	/* rd == rs1: the target uses the old value. */
	exec1(JALR(1, 1, 0), DRAM_BASE + 0x40, 0);
	CHECK_EQ(hart.pc, DRAM_BASE + 0x40, "jalr rd == rs1 target");
	CHECK_EQ(hart.x[1], DRAM_BASE + 4, "jalr rd == rs1 link");

	CHECK(exec1(JALR(3, 1, 2), DRAM_BASE, 0) == EXC_INST_MISALIGNED,
	      "jalr to pc+2 misaligned");
	CHECK(hart.tval == DRAM_BASE + 2 && hart.x[3] == 0 &&
	      hart.csr.mepc == DRAM_BASE,
	      "misaligned jalr traps without writing rd");
	CHECK(exec1(enc_i(0x67, 3, 1, 1, 0), DRAM_BASE, 0) == EXC_ILLEGAL,
	      "jalr funct3 != 0");
}

static void test_branches(void)
{
	static const unsigned f3s[] = {0, 1, 4, 5, 6, 7};

	for (int n = 0; n < 20000; n++) {
		unsigned f3 = f3s[rnd() % 6];
		uint32_t a = operand(), b = rnd() % 4 ? operand() : a;
		int exp;

		switch (f3) {
		case 0: exp = a == b; break;
		case 1: exp = a != b; break;
		case 4: exp = s32(a) < s32(b); break;
		case 5: exp = s32(a) >= s32(b); break;
		case 6: exp = a < b; break;
		default: exp = a >= b; break;
		}
		exec1(enc_b(0x63, f3, 1, 2, 0x40), a, b);
		CHECK_EQ(hart.pc, DRAM_BASE + (exp ? 0x40 : 4), "branch next pc");
	}

	CHECK(exec1(enc_b(0x63, 0, 1, 2, 6), 0, 0) == EXC_INST_MISALIGNED,
	      "taken branch to misaligned target");
	CHECK(exec1(enc_b(0x63, 1, 1, 2, 6), 0, 0) == EXC_NONE,
	      "untaken branch with misaligned target is fine");
	CHECK(exec1(enc_b(0x63, 2, 1, 2, 8), 0, 0) == EXC_ILLEGAL,
	      "reserved branch funct3");
}

static void test_mem(void)
{
	const uint32_t base = DRAM_BASE + 0x1000;
	uint32_t v;

	wr32(base, 0x8081f2f3);
	exec1(enc_i(0x03, 3, 0, 1, 0), base, 0);
	CHECK_EQ(hart.x[3], 0xfffffff3, "lb sign-extends");
	exec1(enc_i(0x03, 3, 4, 1, 1), base, 0);
	CHECK_EQ(hart.x[3], 0xf2, "lbu zero-extends");
	exec1(enc_i(0x03, 3, 1, 1, 2), base, 0);
	CHECK_EQ(hart.x[3], 0xffff8081, "lh sign-extends");
	exec1(enc_i(0x03, 3, 5, 1, 2), base, 0);
	CHECK_EQ(hart.x[3], 0x8081, "lhu zero-extends");
	exec1(enc_i(0x03, 3, 2, 1, -4), base + 4, 0);
	CHECK_EQ(hart.x[3], 0x8081f2f3, "lw negative offset");
	CHECK(ret.mem && !ret.mem_write && ret.mem_addr == base && ret.mem_size == 4,
	      "load retirement record");

	exec1(enc_s(0x23, 0, 1, 2, 3), base, 0xaabbccdd);
	bus_load(&bus, base, 4, &v);
	CHECK_EQ(v, 0xdd81f2f3, "sb writes one byte");
	CHECK(ret.mem_write && ret.mem_val == 0xdd, "sb retirement value");
	exec1(enc_s(0x23, 1, 1, 2, 0), base, 0x12345678);
	bus_load(&bus, base, 4, &v);
	CHECK_EQ(v, 0xdd815678, "sh writes two bytes");
	exec1(SW(2, 1, 0), base, 0xcafef00d);
	bus_load(&bus, base, 4, &v);
	CHECK_EQ(v, 0xcafef00d, "sw");

	for (unsigned off = 1; off < 4; off++) {
		CHECK(exec1(enc_i(0x03, 3, 2, 1, 0), base + off, 0) ==
		      EXC_LOAD_MISALIGNED && hart.tval == base + off &&
		      hart.x[3] == 0, "lw at +%u traps cleanly", off);
		CHECK(exec1(SW(2, 1, 0), base + off, 0) == EXC_STORE_MISALIGNED,
		      "sw at +%u", off);
	}
	CHECK(exec1(enc_i(0x03, 3, 1, 1, 0), base + 1, 0) == EXC_LOAD_MISALIGNED,
	      "lh at +1");
	CHECK(exec1(enc_i(0x03, 3, 1, 1, 0), base + 2, 0) == EXC_NONE, "lh at +2");

	CHECK(exec1(enc_i(0x03, 3, 2, 1, 0), 0x40000000, 0) == EXC_LOAD_ACCESS,
	      "load from unmapped");
	CHECK(exec1(SW(2, 1, 0), ROM_BASE, 0) == EXC_STORE_ACCESS, "store to ROM");
	CHECK(exec1(enc_i(0x03, 3, 3, 1, 0), base, 0) == EXC_ILLEGAL,
	      "ld is not RV32");
	CHECK(exec1(enc_s(0x23, 3, 1, 2, 0), base, 0) == EXC_ILLEGAL,
	      "sd is not RV32");
}

static void test_system(void)
{
	CHECK(exec1(ECALL, 0, 0) == EXC_ECALL_M && hart.csr.mepc == DRAM_BASE &&
	      hart.tval == 0, "ecall");
	CHECK(exec1(EBREAK, 0, 0) == EXC_BREAKPOINT && hart.tval == DRAM_BASE,
	      "ebreak");
	CHECK(exec1(0x0000100f, 0, 0) == EXC_NONE, "fence.i");
	CHECK(exec1(0x0ff0000f, 0, 0) == EXC_NONE, "fence");
	CHECK(exec1(0x30200073, 0, 0) == EXC_NONE && hart.pc == 0, "mret");
	CHECK(exec1(0x10500073, 0, 0) == HART_WFI && hart.pc == DRAM_BASE &&
	      hart.instret == 0, "wfi waits with nothing pending");
	CHECK(exec1(0x30200073 | 1u << 7, 0, 0) == EXC_ILLEGAL,
	      "mret with rd != 0");
	CHECK(exec1(0x00000000, 0, 0) == EXC_ILLEGAL, "all-zero word");
	CHECK(exec1(0xffffffff, 0, 0) == EXC_ILLEGAL, "all-ones word");
	CHECK(exec1(0x00004501, 0, 0) == EXC_ILLEGAL, "compressed encoding");

	hart_reset(&hart, 0x20000000);
	CHECK(hart_step(&hart, &bus, &ret) == EXC_INST_ACCESS &&
	      hart.tval == 0x20000000, "fetch from unmapped");
}

static uint32_t enc_csr(unsigned f3, unsigned rd, unsigned rs1, uint32_t addr)
{
	return addr << 20 | rs1 << 15 | f3 << 12 | rd << 7 | 0x73;
}

/* Run one CSR instruction on the current hart state, x1 as rs1, into x3. */
static int csr1(unsigned f3, unsigned rs1, uint32_t addr, uint32_t x1)
{
	hart.pc = DRAM_BASE;
	hart.x[1] = x1;
	hart.x[3] = 0xdeadbeef;
	wr32(DRAM_BASE, enc_csr(f3, 3, rs1, addr));
	return hart_step(&hart, &bus, &ret);
}

static uint32_t csr_get(uint32_t addr)
{
	if (csr1(2, 0, addr, 0) != EXC_NONE)	/* csrrs x3, addr, x0 */
		return 0xbad0bad0u;
	return hart.x[3];
}

static void test_csr(void)
{
	static const struct { uint32_t addr, reset; } regs[] = {
		{0x300, 0x00001800}, {0x301, 0x40001100}, {0x304, 0},
		{0x305, 0}, {0x310, 0}, {0x320, 0}, {0x340, 0}, {0x341, 0},
		{0x342, 0}, {0x343, 0}, {0x344, 0}, {0xf11, 0}, {0xf12, 0},
		{0xf13, 0}, {0xf14, 0}, {0xf15, 0}, {0x323, 0}, {0x33f, 0},
		{0xb03, 0}, {0xb9f, 0}, {0xc03, 0}, {0xc9f, 0},
	};
	static const uint32_t absent[] = {
		0x302, 0x303, 0x306, 0x311, 0x321, 0x322, 0x345, 0x100, 0x180,
		0x7b0, 0xb01, 0xb81, 0xba0, 0xc20, 0xf10, 0xf16, 0x000, 0xfff,
	};

	hart_reset(&hart, DRAM_BASE);
	for (unsigned i = 0; i < sizeof(regs) / sizeof(regs[0]); i++)
		CHECK(csr_get(regs[i].addr) == regs[i].reset,
		      "csr %03" PRIx32 " reset value", regs[i].addr);
	for (unsigned i = 0; i < sizeof(absent) / sizeof(absent[0]); i++) {
		CHECK(csr1(2, 0, absent[i], 0) == EXC_ILLEGAL,
		      "csr %03" PRIx32 " does not exist", absent[i]);
		CHECK(hart.x[3] == 0xdeadbeef, "illegal access wrote rd");
	}

	/* Read/write semantics on mscratch, register and immediate forms. */
	CHECK(csr1(1, 1, 0x340, 0xf0f0f0f0) == EXC_NONE && hart.x[3] == 0 &&
	      csr_get(0x340) == 0xf0f0f0f0, "csrrw");
	CHECK(csr1(2, 1, 0x340, 0x0000ffff) == EXC_NONE &&
	      hart.x[3] == 0xf0f0f0f0 && csr_get(0x340) == 0xf0f0ffff,
	      "csrrs");
	CHECK(csr1(3, 1, 0x340, 0xff00ff00) == EXC_NONE &&
	      csr_get(0x340) == 0x00f000ff, "csrrc");
	CHECK(csr1(5, 0x15, 0x340, 0) == EXC_NONE && hart.x[3] == 0x00f000ff &&
	      csr_get(0x340) == 0x15, "csrrwi");
	CHECK(csr1(6, 0x0a, 0x340, 0) == EXC_NONE && csr_get(0x340) == 0x1f,
	      "csrrsi");
	CHECK(csr1(7, 0x03, 0x340, 0) == EXC_NONE && csr_get(0x340) == 0x1c,
	      "csrrci");

	/* Read-only CSRs: a read is fine, any write is illegal. */
	CHECK(csr1(2, 0, 0xf14, 0) == EXC_NONE, "csrrs x0 on mhartid");
	CHECK(csr1(7, 0, 0xc00, 0) == EXC_NONE, "csrrci 0 on cycle");
	CHECK(csr1(1, 1, 0xf14, 0) == EXC_ILLEGAL, "csrrw on mhartid");
	CHECK(csr1(2, 1, 0xc02, 1) == EXC_ILLEGAL, "csrrs on instret");
	CHECK(csr1(5, 0, 0xc01, 0) == EXC_ILLEGAL, "csrrwi 0 on time");

	/* WARL fields. */
	csr1(1, 1, 0x300, 0xffffffff);
	CHECK(csr_get(0x300) == 0x00001888, "mstatus WARL");
	csr1(1, 1, 0x301, 0);
	CHECK(csr_get(0x301) == 0x40001100, "misa ignores writes");
	csr1(1, 1, 0x304, 0xffffffff);
	CHECK(csr_get(0x304) == 0x00000888, "mie WARL");
	csr1(1, 1, 0x305, 0x80000103);
	CHECK(csr_get(0x305) == 0x80000101, "mtvec MODE[1] reads 0");
	csr1(1, 1, 0x341, 0x12345677);
	CHECK(csr_get(0x341) == 0x12345674, "mepc[1:0] read 0");
	csr1(1, 1, 0x342, 0x8000001f);
	CHECK(csr_get(0x342) == 0x8000001f, "mcause");
	csr1(1, 1, 0x344, 0xffffffff);
	CHECK(csr_get(0x344) == 0, "mip ignores writes");
	hart.mip = 0xffffffff;
	CHECK(csr_get(0x344) == 0x888, "mip shows the interrupt lines");
	hart.mip = 0;
	csr1(1, 1, 0xb03, 0xffffffff);
	CHECK(csr_get(0xb03) == 0, "mhpmcounter3 reads zero");

	/*
	 * Counters. Each csr_get is one instruction, so minstret goes up by
	 * one between consecutive reads; a write takes effect with no
	 * increment for the writing instruction.
	 */
	hart_reset(&hart, DRAM_BASE);
	CHECK(csr_get(0xb02) == 0 && csr_get(0xb02) == 1 &&
	      csr_get(0xc02) == 2, "minstret counts instructions");
	csr1(1, 1, 0xb02, 0xffffffff);
	CHECK(csr_get(0xb02) == 0xffffffff, "minstret write");
	CHECK(csr_get(0xb02) == 0 && csr_get(0xb82) == 1,
	      "minstret carries into minstreth");
	csr1(1, 1, 0xb80, 7);
	CHECK(csr_get(0xb80) == 7 && csr_get(0xc80) == 7, "mcycleh write");
	csr1(5, 5, 0x320, 0);		/* inhibit CY and IR */
	uint32_t c0 = csr_get(0xb00), i0 = csr_get(0xb02);
	CHECK(csr_get(0xb00) == c0 && csr_get(0xb02) == i0,
	      "mcountinhibit stops both counters");
	csr1(5, 0, 0x320, 0);
	CHECK(csr_get(0xb02) == i0, "inhibit applies to the writing instruction");
	CHECK(csr_get(0xb02) == i0 + 1, "counting resumes");

	hart.mtime = 0x123456789abcdef0ull;
	CHECK(csr_get(0xc01) == 0x9abcdef0 && csr_get(0xc81) == 0x12345678,
	      "time and timeh");

	CHECK(exec1(enc_csr(0, 3, 0, 0x340), 0, 0) == EXC_ILLEGAL,
	      "funct3 0 with a CSR address");
}

/* Run the word at DRAM_BASE with mtvec set to a handler at DRAM_BASE+0x100. */
static int trap1(uint32_t inst, uint32_t x1, uint32_t x2)
{
	hart_reset(&hart, DRAM_BASE);
	hart.csr.mtvec = DRAM_BASE + 0x100;
	hart.csr.mie = true;
	hart.x[1] = x1;
	hart.x[2] = x2;
	hart.x[3] = 0x5a5a5a5a;
	wr32(DRAM_BASE, inst);
	return hart_step(&hart, &bus, &ret);
}

static void test_trap(void)
{
	static const struct {
		uint32_t inst, x1;
		int cause;
		uint32_t tval;
		const char *what;
	} cases[] = {
		{ 0x00000000, 0, EXC_ILLEGAL, 0x00000000, "all-zero word" },
		{ 0xfff0a1f3, 0, EXC_ILLEGAL, 0xfff0a1f3, "csrrs on absent CSR" },
		{ 0x00000073, 0, EXC_ECALL_M, 0, "ecall" },
		{ 0x00100073, 0, EXC_BREAKPOINT, DRAM_BASE, "ebreak" },
		{ 0x0040016f, 0, EXC_INST_MISALIGNED, 0, "jal +4 ok" },
		{ 0x002081e7, DRAM_BASE, EXC_INST_MISALIGNED, DRAM_BASE + 2,
		  "jalr to +2" },
		{ 0x0020a183, DRAM_BASE + 0x201, EXC_LOAD_MISALIGNED,
		  DRAM_BASE + 0x203, "lw at +3" },
		{ 0x00209123, DRAM_BASE + 0x201, EXC_STORE_MISALIGNED,
		  DRAM_BASE + 0x203, "sh at +3" },
	};

	for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		const int got = trap1(cases[i].inst, cases[i].x1, 0x11223344);

		if (cases[i].inst == 0x0040016f) {
			CHECK(got == EXC_NONE && !ret.trap, "%s", cases[i].what);
			continue;
		}
		CHECK(got == cases[i].cause && hart.cause == cases[i].cause,
		      "%s: cause %d", cases[i].what, got);
		CHECK(hart.pc == DRAM_BASE + 0x100 && hart.csr.mepc == DRAM_BASE &&
		      hart.csr.mcause == (uint32_t)cases[i].cause &&
		      hart.csr.mtval == cases[i].tval,
		      "%s: pc %08" PRIx32 " mepc %08" PRIx32 " mtval %08" PRIx32,
		      cases[i].what, hart.pc, hart.csr.mepc, hart.csr.mtval);
		CHECK(!hart.csr.mie && hart.csr.mpie, "%s: MIE stacked",
		      cases[i].what);
		CHECK(hart.x[3] == 0x5a5a5a5a, "%s: rd untouched", cases[i].what);
		CHECK(ret.trap && ret.pc == DRAM_BASE && ret.inst == cases[i].inst &&
		      ret.next_pc == DRAM_BASE + 0x100 && ret.rd == 0 && !ret.mem,
		      "%s: retirement record", cases[i].what);
		CHECK(hart.csr.minstret == 0 && hart.csr.mcycle == 1,
		      "%s: minstret %" PRIu64 " mcycle %" PRIu64, cases[i].what,
		      hart.csr.minstret, hart.csr.mcycle);
		CHECK(!hart_trap_fatal(&hart, got), "%s: not fatal with a handler",
		      cases[i].what);
	}

	/* A misaligned store writes nothing. */
	uint32_t v;
	wr32(DRAM_BASE + 0x200, 0);
	wr32(DRAM_BASE + 0x204, 0);
	trap1(0x0020a123, DRAM_BASE + 0x201, 0xffffffff);	/* sw x2, 2(x1) */
	bus_load(&bus, DRAM_BASE + 0x200, 4, &v);
	CHECK(v == 0, "misaligned sw left memory alone");
	bus_load(&bus, DRAM_BASE + 0x204, 4, &v);
	CHECK(v == 0, "misaligned sw left the next word alone");

	/* Vectored mode does not move synchronous exceptions. */
	hart_reset(&hart, DRAM_BASE);
	hart.csr.mtvec = DRAM_BASE + 0x101;
	wr32(DRAM_BASE, 0x00000073);
	hart_step(&hart, &bus, &ret);
	CHECK_EQ(hart.pc, DRAM_BASE + 0x100, "vectored mtvec, ecall at base");

	/* MRET: back to mepc, MIE from MPIE, MPIE set. */
	hart_reset(&hart, DRAM_BASE);
	hart.csr.mepc = DRAM_BASE + 0x40;
	hart.csr.mpie = false;
	hart.csr.mie = true;
	wr32(DRAM_BASE, 0x30200073);
	CHECK(hart_step(&hart, &bus, &ret) == EXC_NONE &&
	      hart.pc == DRAM_BASE + 0x40 && ret.next_pc == DRAM_BASE + 0x40 &&
	      !ret.trap, "mret jumps to mepc");
	CHECK(!hart.csr.mie && hart.csr.mpie, "mret restores MIE, sets MPIE");
	CHECK(hart.csr.minstret == 1, "mret retires");

	/* Round trip: trap, handler skips the instruction, mret. */
	hart_reset(&hart, DRAM_BASE);
	hart.csr.mtvec = DRAM_BASE + 0x100;
	hart.csr.mie = true;
	wr32(DRAM_BASE, 0x00100073);			/* ebreak            */
	wr32(DRAM_BASE + 4, ADDI(5, 0, 7));		/* li t0, 7          */
	wr32(DRAM_BASE + 0x100, enc_csr(2, 6, 0, 0x341)); /* csrr t1, mepc   */
	wr32(DRAM_BASE + 0x104, ADDI(6, 6, 4));
	wr32(DRAM_BASE + 0x108, enc_csr(1, 0, 6, 0x341)); /* csrw mepc, t1   */
	wr32(DRAM_BASE + 0x10c, 0x30200073);		/* mret              */
	for (int n = 0; n < 6; n++)
		hart_step(&hart, &bus, &ret);
	CHECK(hart.x[5] == 7 && hart.pc == DRAM_BASE + 8 && hart.csr.mie &&
	      hart.csr.mpie, "trap and return round trip");
	CHECK(hart.csr.minstret == 5, "round trip retires five");

	/* What ends a simulation. */
	hart_reset(&hart, DRAM_BASE);
	CHECK(hart_trap_fatal(&hart, EXC_ILLEGAL), "no handler: fatal");
	CHECK(!hart_trap_fatal(&hart, EXC_NONE), "no trap: not fatal");
	hart.csr.mtvec = DRAM_BASE + 0x100;
	CHECK(!hart_trap_fatal(&hart, EXC_ECALL_M), "handler: not fatal");
	CHECK(hart_trap_fatal(&hart, EXC_LOAD_ACCESS), "access fault: fatal");

	/* A fetch fault traps with no instruction. */
	hart_reset(&hart, 0x20000000);
	hart.csr.mtvec = DRAM_BASE + 0x100;
	CHECK(hart_step(&hart, &bus, &ret) == EXC_INST_ACCESS && ret.trap &&
	      ret.inst == 0 && hart.csr.mtval == 0x20000000 &&
	      hart.pc == DRAM_BASE + 0x100, "fetch fault traps");
}

static void test_irq(void)
{
	uint32_t v;

	/* The syscon line register keeps only the three mip bits. */
	CHECK(bus_store(&bus, SYSCON_BASE + SYSCON_IRQ, 4, 0xffffffff) == 0 &&
	      bus_load(&bus, SYSCON_BASE + SYSCON_IRQ, 4, &v) == 0 &&
	      v == 0x888, "syscon irq mask");
	bus.syscon.irq = 0;

	/* Priority MEI > MSI > MTI; mie and mstatus.MIE gate. */
	hart_reset(&hart, DRAM_BASE);
	hart.mip = 0x888;
	CHECK(hart_irq(&hart) == -1, "MIE clear: none");
	hart.csr.mie = true;
	CHECK(hart_irq(&hart) == -1, "mie clear: none");
	hart.csr.mie_reg = 0x888;
	CHECK(hart_irq(&hart) == IRQ_MEI, "MEI first");
	hart.mip = 0x088;
	CHECK(hart_irq(&hart) == IRQ_MSI, "then MSI");
	hart.mip = 0x080;
	CHECK(hart_irq(&hart) == IRQ_MTI, "then MTI");
	hart.csr.mie_reg = 0x008;
	CHECK(hart_irq(&hart) == -1, "pending but not enabled");

	/* Entry: mepc is the interrupted instruction, which has not run. */
	hart_reset(&hart, DRAM_BASE);
	hart.csr.mtvec = DRAM_BASE + 0x100;
	hart.csr.mie = true;
	hart.x[5] = 1;
	wr32(DRAM_BASE, ADDI(5, 5, 1));
	hart_interrupt(&hart, &bus, &ret, IRQ_MTI);
	CHECK(hart.pc == DRAM_BASE + 0x100 && hart.csr.mepc == DRAM_BASE &&
	      hart.csr.mcause == 0x80000007 && hart.csr.mtval == 0 &&
	      hart.x[5] == 1, "interrupt entry");
	CHECK(!hart.csr.mie && hart.csr.mpie, "interrupt stacks MIE");
	CHECK(ret.trap && ret.pc == DRAM_BASE && ret.inst == ADDI(5, 5, 1) &&
	      ret.next_pc == DRAM_BASE + 0x100 && ret.rd == 0,
	      "interrupt record");
	CHECK(hart.csr.minstret == 0, "an interrupt does not retire");

	/* Vectored: base + 4 * code for interrupts only. */
	hart_reset(&hart, DRAM_BASE);
	hart.csr.mtvec = DRAM_BASE + 0x101;
	hart_interrupt(&hart, &bus, &ret, IRQ_MEI);
	CHECK_EQ(hart.pc, DRAM_BASE + 0x100 + 44, "vectored MEI");
	hart_reset(&hart, DRAM_BASE);
	hart.csr.mtvec = DRAM_BASE + 0x101;
	hart_interrupt(&hart, &bus, &ret, IRQ_MSI);
	CHECK_EQ(hart.pc, DRAM_BASE + 0x100 + 12, "vectored MSI");

	/* WFI completes once an enabled interrupt is pending, MIE or not. */
	hart_reset(&hart, DRAM_BASE);
	wr32(DRAM_BASE, 0x10500073);
	hart.mip = 0x080;
	CHECK(hart_step(&hart, &bus, &ret) == HART_WFI, "wfi: mie clear");
	hart.csr.mie_reg = 0x080;
	CHECK(hart_step(&hart, &bus, &ret) == EXC_NONE &&
	      hart.pc == DRAM_BASE + 4 && !ret.trap, "wfi: woken");
}

/* Sum 1..100 in a loop and report the result through syscon. */
static void test_program(void)
{
	const uint32_t prog[] = {
		ADDI(10, 0, 0),			/* a0 = 0       */
		ADDI(11, 0, 100),		/* a1 = 100     */
		enc_r(0x33, 10, 0, 10, 11, 0),	/* a0 += a1     */
		ADDI(11, 11, -1),		/* a1--         */
		enc_b(0x63, 1, 11, 0, -8),	/* bnez a1, -8  */
		LUI(12, SYSCON_BASE),
		SW(10, 12, SYSCON_EXIT),
		JAL(0, 0),			/* not reached  */
	};
	uint64_t steps = 0;

	hart_reset(&hart, DRAM_BASE);
	for (unsigned i = 0; i < sizeof(prog) / sizeof(prog[0]); i++)
		wr32(DRAM_BASE + 4 * i, prog[i]);
	while (!bus.syscon.exited && steps < 10000) {
		CHECK(hart_step(&hart, &bus, &ret) == EXC_NONE, "program step");
		steps++;
	}
	CHECK(bus.syscon.exited && bus.syscon.exit_code == 5050,
	      "sum program exit code %" PRIu32, bus.syscon.exit_code);
	CHECK(hart.instret == 2 + 3 * 100 + 2, "instret %" PRIu64, hart.instret);
	bus.syscon.exited = false;
}

/* --- ELF loader ------------------------------------------------------ */

static void put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v)
{
	put16(p, (uint16_t)v);
	put16(p + 2, (uint16_t)(v >> 16));
}

/*
 * Build a minimal executable: one PT_LOAD segment at paddr holding
 * `code`, with memsz = filesz + bss.
 */
static size_t make_elf(uint8_t *buf, uint32_t paddr, const uint32_t *code,
		       unsigned n, uint32_t bss)
{
	const uint32_t off = 52 + 32;

	memset(buf, 0, off + 4 * n);
	memcpy(buf, "\177ELF", 4);
	buf[4] = 1; buf[5] = 1; buf[6] = 1;
	put16(buf + 16, 2);		/* ET_EXEC */
	put16(buf + 18, 243);		/* EM_RISCV */
	put32(buf + 20, 1);
	put32(buf + 24, paddr);		/* e_entry */
	put32(buf + 28, 52);		/* e_phoff */
	put16(buf + 40, 52);
	put16(buf + 42, 32);
	put16(buf + 44, 1);
	put32(buf + 52 + 0, 1);		/* PT_LOAD */
	put32(buf + 52 + 4, off);
	put32(buf + 52 + 8, paddr);
	put32(buf + 52 + 12, paddr);
	put32(buf + 52 + 16, 4 * n);
	put32(buf + 52 + 20, 4 * n + bss);
	for (unsigned i = 0; i < n; i++)
		put32(buf + off + 4 * i, code[i]);
	return off + 4 * n;
}

static void test_elf(void)
{
	const uint32_t code[] = {
		LUI(5, SYSCON_BASE), ADDI(6, 0, 42), SW(6, 5, 0),
	};
	uint8_t img[256], bad[256];
	const char *err = NULL;
	uint32_t entry = 0, v;
	size_t len;

	/* Dirty the bss region first so zeroing is observable. */
	wr32(DRAM_BASE + 0x200 + 12, 0xdeadbeef);
	len = make_elf(img, DRAM_BASE + 0x200, code, 3, 16);
	CHECK(elf_load_mem(&bus, img, len, &entry, &err) == 0,
	      "load valid image: %s", err ? err : "");
	CHECK_EQ(entry, DRAM_BASE + 0x200, "entry point");
	bus_load(&bus, DRAM_BASE + 0x200 + 12, 4, &v);
	CHECK_EQ(v, 0, "bss zeroed");

	hart_reset(&hart, entry);
	for (int i = 0; i < 3; i++)
		hart_step(&hart, &bus, &ret);
	CHECK(bus.syscon.exited && bus.syscon.exit_code == 42, "loaded program ran");
	bus.syscon.exited = false;

	len = make_elf(img, ROM_BASE, code, 3, 0);
	CHECK(elf_load_mem(&bus, img, len, &entry, &err) == 0, "load into ROM");

#define REJECT(mutate, what)						\
	do {								\
		memcpy(bad, img, len);					\
		mutate;							\
		err = NULL;						\
		CHECK(elf_load_mem(&bus, bad, len, &entry, &err) != 0 && err, \
		      "reject: %s", what);				\
	} while (0)

	REJECT(bad[0] = 0, "bad magic");
	REJECT(bad[4] = 2, "ELFCLASS64");
	REJECT(bad[5] = 2, "big-endian");
	REJECT(put16(bad + 16, 1), "ET_REL");
	REJECT(put16(bad + 18, 62), "x86-64");
	REJECT(put32(bad + 36, 1), "RVC flag");
	REJECT(put16(bad + 44, 0), "no program headers");
	REJECT(put16(bad + 44, 4), "program headers past EOF");
	REJECT(put32(bad + 52 + 16, 0x100), "filesz past EOF");
	REJECT(put32(bad + 52 + 20, 4), "filesz > memsz");
	REJECT(put32(bad + 52 + 12, 0x40000000), "segment unmapped");
	REJECT(put32(bad + 52 + 12, ROM_BASE + ROM_SIZE - 4), "segment straddles ROM end");
	CHECK(elf_load_mem(&bus, img, 20, &entry, &err) != 0, "reject: truncated");
#undef REJECT
}

int main(void)
{
	if (bus_init(&bus, 1u << 20)) {
		fprintf(stderr, "bus_init failed\n");
		return 1;
	}

	test_bus();
	test_alu();
	test_mul();
	test_div();
	test_upper();
	test_jumps();
	test_branches();
	test_mem();
	test_system();
	test_csr();
	test_trap();
	test_irq();
	test_program();
	test_elf();

	bus_free(&bus);
	if (failures) {
		printf("[tsim] FAILED: %u of %u checks\n", failures, checks);
		return 1;
	}
	printf("[tsim] PASS (%u checks)\n", checks);
	return 0;
}
