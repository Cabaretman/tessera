/*
 * Vectored mtvec: interrupts go to base + 4 * code, exceptions to the
 * base. Each table entry jumps to a stub that records its own number
 * in s8.
 */

#include "test.h"

#define RAISE_AND_WAIT(lines)		\
	li	a0, SYSCON_IRQ;		\
	li	a1, lines;		\
	sw	a1, 0(a0);		\
	csrsi	mstatus, 8;		\
	NOPS_3; NOPS_3; NOPS_3;		\
	csrci	mstatus, 8

	TEST_BEGIN
	la	t5, table
	ori	t5, t5, 1
	csrw	mtvec, t5
	li	a1, 0x888
	csrw	mie, a1

	TEST_TRAP_BEGIN(1)
	RAISE_AND_WAIT(IRQ_MSI)
	TEST_EXPECT(s5, 1)
	TEST_EXPECT(s8, 3)

	TEST_TRAP_BEGIN(2)
	RAISE_AND_WAIT(IRQ_MTI)
	TEST_EXPECT(s5, 1)
	TEST_EXPECT(s8, 7)

	TEST_TRAP_BEGIN(3)
	RAISE_AND_WAIT(IRQ_MEI)
	TEST_EXPECT(s5, 1)
	TEST_EXPECT(s8, 11)

	/* An exception still uses the base, entry 0. */
	TEST_TRAP_BEGIN(4)
	li	s8, -1
	ecall
	TEST_EXPECT(s5, 1)
	TEST_EXPECT(s8, 0)

	TEST_END

/* The table must be 4-byte aligned; entry n is at table + 4n. */
	.balign	64
table:
	j	vec0			/* exceptions */
	j	test_fail
	j	test_fail
	j	vec3			/* MSI */
	j	test_fail
	j	test_fail
	j	test_fail
	j	vec7			/* MTI */
	j	test_fail
	j	test_fail
	j	test_fail
	j	vec11			/* MEI */

vec0:	li	s8, 0
	csrr	t5, mepc
	addi	t5, t5, 4
	csrw	mepc, t5
	addi	s5, s5, 1
	mret
vec3:	li	s8, 3
	j	irq
vec7:	li	s8, 7
	j	irq
vec11:	li	s8, 11
irq:	li	t5, SYSCON_IRQ
	sw	zero, 0(t5)
	addi	s5, s5, 1
	mret
