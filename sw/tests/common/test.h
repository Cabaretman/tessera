/*
 * Assembly macros for directed ISA tests.
 *
 * A test file includes this header, opens with TEST_BEGIN, lists
 * numbered cases and closes with TEST_END. Each case loads its number
 * into gp before running, so a failure reports which case failed.
 *
 * Register use: a0/a1 are sources, a2 the destination, a3 a copy used
 * by the bypass variants, t6 the expected value. Cases never rely on
 * a register value left behind by an earlier case.
 *
 * The *_BYPASS variants put 0-2 NOPs between producer and consumer.
 * They test nothing on tsim but cover each forwarding distance once the
 * pipeline runs the same binaries.
 */
#ifndef TESSERA_TEST_H
#define TESSERA_TEST_H

#define TESTNUM gp

#define TEST_BEGIN		\
	.text;			\
	.globl test_entry;	\
test_entry:

#define TEST_END		\
	j test_pass

#define NOPS_0
#define NOPS_1 nop
#define NOPS_2 nop; nop
#define NOPS_3 nop; nop; nop
#define NOPS(n) NOPS_ ## n

/* Run `code`, then require reg == expected. */
#define TEST_CASE(n, reg, expected, ...)	\
test_ ## n:					\
	li TESTNUM, n;				\
	__VA_ARGS__;				\
	li t6, expected;			\
	beq reg, t6, 1f;			\
	j test_fail;				\
1:

/* Register-register ALU operations. */

#define TEST_RR_OP(n, inst, exp, v1, v2) \
	TEST_CASE(n, a2, exp, li a0, v1; li a1, v2; inst a2, a0, a1)

#define TEST_RR_SRC1_EQ_DEST(n, inst, exp, v1, v2) \
	TEST_CASE(n, a0, exp, li a0, v1; li a1, v2; inst a0, a0, a1)

#define TEST_RR_SRC2_EQ_DEST(n, inst, exp, v1, v2) \
	TEST_CASE(n, a1, exp, li a0, v1; li a1, v2; inst a1, a0, a1)

#define TEST_RR_SRC12_EQ_DEST(n, inst, exp, v1) \
	TEST_CASE(n, a0, exp, li a0, v1; inst a0, a0, a0)

#define TEST_RR_ZEROSRC1(n, inst, exp, v) \
	TEST_CASE(n, a2, exp, li a1, v; inst a2, x0, a1)

#define TEST_RR_ZEROSRC2(n, inst, exp, v) \
	TEST_CASE(n, a2, exp, li a0, v; inst a2, a0, x0)

#define TEST_RR_ZERODEST(n, inst, v1, v2) \
	TEST_CASE(n, x0, 0, li a0, v1; li a1, v2; inst x0, a0, a1)

#define TEST_RR_DEST_BYPASS(n, d, inst, exp, v1, v2) \
	TEST_CASE(n, a3, exp, li a0, v1; li a1, v2; inst a2, a0, a1; \
		  NOPS(d); mv a3, a2)

#define TEST_RR_SRC_BYPASS(n, d1, d2, inst, exp, v1, v2) \
	TEST_CASE(n, a2, exp, li a0, v1; NOPS(d1); li a1, v2; NOPS(d2); \
		  inst a2, a0, a1)

/* Register-immediate ALU operations. */

#define TEST_IMM_OP(n, inst, exp, v1, imm) \
	TEST_CASE(n, a2, exp, li a0, v1; inst a2, a0, imm)

#define TEST_IMM_SRC1_EQ_DEST(n, inst, exp, v1, imm) \
	TEST_CASE(n, a0, exp, li a0, v1; inst a0, a0, imm)

#define TEST_IMM_ZEROSRC1(n, inst, exp, imm) \
	TEST_CASE(n, a2, exp, inst a2, x0, imm)

#define TEST_IMM_ZERODEST(n, inst, v1, imm) \
	TEST_CASE(n, x0, 0, li a0, v1; inst x0, a0, imm)

#define TEST_IMM_DEST_BYPASS(n, d, inst, exp, v1, imm) \
	TEST_CASE(n, a3, exp, li a0, v1; inst a2, a0, imm; NOPS(d); mv a3, a2)

#define TEST_IMM_SRC_BYPASS(n, d, inst, exp, v1, imm) \
	TEST_CASE(n, a2, exp, li a0, v1; NOPS(d); inst a2, a0, imm)

/* Loads and stores. `base` is a label in the test's data section. */

#define TEST_LD_OP(n, inst, exp, off, base) \
	TEST_CASE(n, a2, exp, la a0, base; inst a2, off(a0))

#define TEST_LD_DEST_BYPASS(n, d, inst, exp, off, base) \
	TEST_CASE(n, a3, exp, la a0, base; inst a2, off(a0); NOPS(d); \
		  mv a3, a2)

#define TEST_LD_SRC_BYPASS(n, d, inst, exp, off, base) \
	TEST_CASE(n, a2, exp, la a0, base; NOPS(d); inst a2, off(a0))

/* Store `val`, read it back with `ld`, which must return `exp`. */
#define TEST_ST_OP(n, ld, st, exp, val, off, base) \
	TEST_CASE(n, a2, exp, la a0, base; li a1, val; st a1, off(a0); \
		  ld a2, off(a0))

#define TEST_ST_SRC_BYPASS(n, d1, d2, ld, st, exp, val, off, base) \
	TEST_CASE(n, a2, exp, la a0, base; NOPS(d1); li a1, val; NOPS(d2); \
		  st a1, off(a0); ld a2, off(a0))

/*
 * Conditional branches. A taken case checks both a forward and a
 * backward branch; a not-taken case checks that execution falls
 * through.
 */

#define TEST_BR_TAKEN(n, inst, v1, v2)	\
test_ ## n:				\
	li TESTNUM, n;			\
	li a0, v1;			\
	li a1, v2;			\
	inst a0, a1, 2f;		\
	j test_fail;			\
1:	j 3f;				\
2:	inst a0, a1, 1b;		\
	j test_fail;			\
3:

#define TEST_BR_NOT_TAKEN(n, inst, v1, v2)	\
test_ ## n:					\
	li TESTNUM, n;				\
	li a0, v1;				\
	li a1, v2;				\
	inst a0, a1, 1f;			\
	j 2f;					\
1:	j test_fail;				\
2:

/*
 * Traps. TRAP_SETUP installs trap_skip (crt0.S) as the handler. A trap
 * case opens with TEST_TRAP_BEGIN, sets up, marks the instruction that
 * must trap with TRAP_AT, and closes with TEST_TRAP_END, which requires
 * exactly one trap, with the given cause, at that instruction, and a
 * tval equal to t6 after the trailing code has run. TEST_EXPECT checks
 * a register afterwards, for instance that rd was not written.
 */

/* Interrupt lines, driven by the system controller; bits as in mip. */
#define SYSCON_IRQ		0x10004008
#define IRQ_MSI			(1 << 3)
#define IRQ_MTI			(1 << 7)
#define IRQ_MEI			(1 << 11)

#define CAUSE_INST_MISALIGNED	0
#define CAUSE_ILLEGAL		2
#define CAUSE_BREAKPOINT	3
#define CAUSE_LOAD_MISALIGNED	4
#define CAUSE_STORE_MISALIGNED	6
#define CAUSE_ECALL_M		11

#define TRAP_SETUP		\
	la t5, trap_skip;	\
	csrw mtvec, t5

#define TEST_TRAP_BEGIN(n)	\
test_ ## n:			\
	li TESTNUM, n;		\
	li s5, 0

#define TRAP_AT(n) trap_ ## n:

#define TEST_TRAP_END(n, cause, ...)		\
	li t5, 1;				\
	beq s5, t5, 1f;				\
	j test_fail;				\
1:	li t5, cause;				\
	beq s2, t5, 1f;				\
	j test_fail;				\
1:	la t5, trap_ ## n;			\
	beq s3, t5, 1f;				\
	j test_fail;				\
1:	__VA_ARGS__;				\
	beq s4, t6, 1f;				\
	j test_fail;				\
1:

/* tval forms for TEST_TRAP_END. */
#define TVAL_ZERO(n)	li t6, 0
#define TVAL_PC(n)	la t6, trap_ ## n
#define TVAL_INSN(n)	la t6, trap_ ## n; lw t6, 0(t6)

#define TEST_EXPECT(reg, val)	\
	li t6, val;		\
	beq reg, t6, 1f;	\
	j test_fail;		\
1:

/* No trap at all for a case that must not trap. */
#define TEST_NO_TRAP		\
	beq s5, zero, 1f;	\
	j test_fail;		\
1:

#endif
