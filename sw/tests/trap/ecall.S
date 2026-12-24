/* ECALL and EBREAK: causes, mtval, and that a trap does not retire */

#include "test.h"

	TEST_BEGIN
	TRAP_SETUP

	TEST_TRAP_BEGIN(1)
TRAP_AT(1)
	ecall
	TEST_TRAP_END(1, CAUSE_ECALL_M, TVAL_ZERO(1))

	TEST_TRAP_BEGIN(2)
TRAP_AT(2)
	ebreak
	TEST_TRAP_END(2, CAUSE_BREAKPOINT, TVAL_PC(2))

	/* Registers other than the handler's survive the round trip. */
	TEST_TRAP_BEGIN(3)
	li	a0, 0x01234567
	li	a1, 0x89abcdef
	li	a2, 0x5a5a5a5a
TRAP_AT(3)
	ecall
	TEST_TRAP_END(3, CAUSE_ECALL_M, TVAL_ZERO(3))
	TEST_EXPECT(a0, 0x01234567)
	TEST_EXPECT(a1, 0x89abcdef)
	TEST_EXPECT(a2, 0x5a5a5a5a)

	/* Five in a loop. */
	TEST_TRAP_BEGIN(4)
	li	a0, 5
1:	ecall
	addi	a0, a0, -1
	bnez	a0, 1b
	TEST_EXPECT(s5, 5)

	/* A trapping instruction does not count in minstret; the handler's
	   seven instructions, MRET included, do. The first read counts
	   itself, so the difference is 8. */
	TEST_TRAP_BEGIN(5)
	csrr	a0, minstret
	ecall
	csrr	a1, minstret
	sub	a2, a1, a0
	TEST_EXPECT(a2, 8)

	TEST_TRAP_BEGIN(6)
	csrr	a0, minstret
	ebreak
	csrr	a1, minstret
	sub	a2, a1, a0
	TEST_EXPECT(a2, 8)

	/* Back to back with a dependent instruction on either side. */
	TEST_TRAP_BEGIN(7)
	li	a0, 1
	addi	a0, a0, 1
TRAP_AT(7)
	ebreak
	addi	a0, a0, 1
	TEST_TRAP_END(7, CAUSE_BREAKPOINT, TVAL_PC(7))
	TEST_EXPECT(a0, 3)

	TEST_END
