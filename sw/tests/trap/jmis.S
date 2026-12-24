/* Jumps and branches to a misaligned target: mcause 0, mtval the
   target, no link written, no transfer */

#include "test.h"

	TEST_BEGIN
	TRAP_SETUP

	/* JAL to pc+6. */
	TEST_TRAP_BEGIN(1)
	li	ra, 0x5a
TRAP_AT(1)
	.word	0x006000ef		/* jal ra, .+6 */
	TEST_TRAP_END(1, CAUSE_INST_MISALIGNED, la t6, trap_1 + 6)
	TEST_EXPECT(ra, 0x5a)

	/* JAL backwards to pc-2. */
	TEST_TRAP_BEGIN(2)
	li	ra, 0x5a
TRAP_AT(2)
	.word	0xfffff0ef		/* jal ra, .-2 */
	TEST_TRAP_END(2, CAUSE_INST_MISALIGNED, la t6, trap_2 - 2)
	TEST_EXPECT(ra, 0x5a)

	/* JALR: bit 0 of the sum is cleared first, so +1 is fine and +2
	   and +3 both go to +2. */
	TEST_TRAP_BEGIN(3)
	la	a0, dest_3
	li	ra, 0x5a
TRAP_AT(3)
	jalr	ra, 2(a0)
	TEST_TRAP_END(3, CAUSE_INST_MISALIGNED, la t6, dest_3 + 2)
	TEST_EXPECT(ra, 0x5a)
	j	done_3
dest_3:	j	test_fail
	j	test_fail
done_3:

	TEST_TRAP_BEGIN(4)
	la	a0, dest_4
	li	ra, 0x5a
TRAP_AT(4)
	jalr	ra, 3(a0)
	TEST_TRAP_END(4, CAUSE_INST_MISALIGNED, la t6, dest_4 + 2)
	TEST_EXPECT(ra, 0x5a)
	j	done_4
dest_4:	j	test_fail
	j	test_fail
done_4:

	TEST_TRAP_BEGIN(5)
	la	a0, dest_5
	jalr	ra, 1(a0)
link_5:	j	test_fail
dest_5:	TEST_NO_TRAP
	la	t6, link_5
	beq	ra, t6, 1f
	j	test_fail
1:

	/* rd == rs1: the target uses the old rs1, and rd is not written. */
	TEST_TRAP_BEGIN(6)
	la	a0, dest_6 + 2
	mv	a1, a0
TRAP_AT(6)
	jalr	a0, 0(a0)
	TEST_TRAP_END(6, CAUSE_INST_MISALIGNED, mv t6, a1)
	beq	a0, a1, done_6
	j	test_fail
dest_6:	j	test_fail
	j	test_fail
done_6:

	/* Taken branches trap; not-taken ones do not look at the target. */
	TEST_TRAP_BEGIN(7)
TRAP_AT(7)
	.word	0x00000363		/* beq x0, x0, .+6 */
	TEST_TRAP_END(7, CAUSE_INST_MISALIGNED, la t6, trap_7 + 6)

	TEST_TRAP_BEGIN(8)
	li	a0, 1
TRAP_AT(8)
	.word	0xfe051fe3		/* bne a0, x0, .-2 */
	TEST_TRAP_END(8, CAUSE_INST_MISALIGNED, la t6, trap_8 - 2)

	TEST_TRAP_BEGIN(9)
	li	a0, 1
	.word	0x00050363		/* beq a0, x0, .+6, not taken */
	.word	0x00001363		/* bne x0, x0, .+6, not taken */
	TEST_NO_TRAP

	/* A misaligned branch right behind the producer of its operand. */
	TEST_TRAP_BEGIN(10)
	li	a0, 0
	addi	a0, a0, 3
TRAP_AT(10)
	.word	0x00051363		/* bne a0, x0, .+6 */
	TEST_TRAP_END(10, CAUSE_INST_MISALIGNED, la t6, trap_10 + 6)

	TEST_END
