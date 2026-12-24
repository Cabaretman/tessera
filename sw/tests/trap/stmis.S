/* Misaligned stores: mcause 6, mtval the address, memory untouched */

#include "test.h"

#define TEST_ST_MIS(n, inst, off)		\
	TEST_TRAP_BEGIN(n);			\
	la	a0, tdat;			\
	li	a1, -1;				\
TRAP_AT(n)					\
	inst	a1, off(a0);			\
	TEST_TRAP_END(n, CAUSE_STORE_MISALIGNED, la t6, tdat + off); \
	lw	a2, 0(a0);			\
	TEST_EXPECT(a2, 0);			\
	lw	a2, 4(a0);			\
	TEST_EXPECT(a2, 0)

	TEST_BEGIN
	TRAP_SETUP

	TEST_ST_MIS(1, sh, 1)
	TEST_ST_MIS(2, sh, 3)
	TEST_ST_MIS(3, sh, 5)
	TEST_ST_MIS(4, sw, 1)
	TEST_ST_MIS(5, sw, 2)
	TEST_ST_MIS(6, sw, 3)
	TEST_ST_MIS(7, sw, 7)

	/* Aligned to the access size is enough. */
	TEST_TRAP_BEGIN(8)
	la	a0, tdat
	li	a1, 0x12345678
	sb	a1, 3(a0)
	sh	a1, 4(a0)
	TEST_NO_TRAP
	lw	a2, 0(a0)
	TEST_EXPECT(a2, 0x78000000)
	lw	a2, 4(a0)
	TEST_EXPECT(a2, 0x00005678)
	sw	zero, 0(a0)
	sw	zero, 4(a0)

	/* A load right after a trapping store finds the old value. */
	TEST_TRAP_BEGIN(9)
	la	a0, tdat
	li	a1, -1
TRAP_AT(9)
	sw	a1, 2(a0)
	lw	a2, 0(a0)
	TEST_TRAP_END(9, CAUSE_STORE_MISALIGNED, la t6, tdat + 2)
	TEST_EXPECT(a2, 0)

	TEST_END

	.data
	.balign	8
tdat:	.word	0, 0
