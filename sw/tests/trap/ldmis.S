/* Misaligned loads: mcause 4, mtval the address, rd untouched */

#include "test.h"

#define TEST_LD_MIS(n, inst, off)		\
	TEST_TRAP_BEGIN(n);			\
	la	a0, tdat;			\
	li	a2, 0x5a;			\
TRAP_AT(n)					\
	inst	a2, off(a0);			\
	TEST_TRAP_END(n, CAUSE_LOAD_MISALIGNED, la t6, tdat + off); \
	TEST_EXPECT(a2, 0x5a)

#define TEST_LD_OK(n, inst, off, exp)		\
	TEST_TRAP_BEGIN(n);			\
	la	a0, tdat;			\
	inst	a2, off(a0);			\
	TEST_NO_TRAP;				\
	TEST_EXPECT(a2, exp)

	TEST_BEGIN
	TRAP_SETUP

	TEST_LD_MIS(1, lh, 1)
	TEST_LD_MIS(2, lh, 3)
	TEST_LD_MIS(3, lhu, 1)
	TEST_LD_MIS(4, lhu, 5)
	TEST_LD_MIS(5, lw, 1)
	TEST_LD_MIS(6, lw, 2)
	TEST_LD_MIS(7, lw, 3)
	TEST_LD_MIS(8, lw, 6)

	/* Aligned to the access size is enough. */
	TEST_LD_OK(9, lh, 2, 0xffff8899)
	TEST_LD_OK(10, lhu, 6, 0x00001122)
	TEST_LD_OK(11, lb, 1, 0xffffffaa)
	TEST_LD_OK(12, lbu, 3, 0x00000088)
	TEST_LD_OK(13, lw, 4, 0x11223344)

	/* The address, not the offset, decides. */
	TEST_TRAP_BEGIN(14)
	la	a0, tdat + 3
	li	a2, 0x5a
TRAP_AT(14)
	lw	a2, -2(a0)
	TEST_TRAP_END(14, CAUSE_LOAD_MISALIGNED, la t6, tdat + 1)
	TEST_EXPECT(a2, 0x5a)

	TEST_LD_OK(15, lw, 4, 0x11223344)
	TEST_TRAP_BEGIN(16)
	la	a0, tdat + 3
	lw	a2, 1(a0)
	TEST_NO_TRAP
	TEST_EXPECT(a2, 0x11223344)

	/* A dependent instruction after the trap sees the old rd. */
	TEST_TRAP_BEGIN(17)
	la	a0, tdat
	li	a2, 7
TRAP_AT(17)
	lw	a2, 1(a0)
	addi	a3, a2, 1
	TEST_TRAP_END(17, CAUSE_LOAD_MISALIGNED, la t6, tdat + 1)
	TEST_EXPECT(a3, 8)

	TEST_END

	.data
	.balign	8
tdat:	.word	0x8899aabb, 0x11223344
