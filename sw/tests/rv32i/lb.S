/* lb: LB, sign-extended byte loads */

#include "test.h"

	TEST_BEGIN

	TEST_LD_OP(1, lb, 0xffffffff, 0, tdat)
	TEST_LD_OP(2, lb, 0x00000000, 1, tdat)
	TEST_LD_OP(3, lb, 0xffffffff, 2, tdat)
	TEST_LD_OP(4, lb, 0x00000000, 3, tdat)
	TEST_LD_OP(5, lb, 0x00000000, 4, tdat)
	TEST_LD_OP(6, lb, 0xffffffff, 5, tdat)
	TEST_LD_OP(7, lb, 0x00000000, 6, tdat)
	TEST_LD_OP(8, lb, 0xffffffff, 7, tdat)
	TEST_LD_OP(9, lb, 0xfffffff0, 8, tdat)
	TEST_LD_OP(10, lb, 0x0000000f, 9, tdat)
	TEST_LD_OP(11, lb, 0xfffffff0, 10, tdat)
	TEST_LD_OP(12, lb, 0x0000000f, 11, tdat)
	TEST_LD_OP(13, lb, 0x0000000f, 12, tdat)
	TEST_LD_OP(14, lb, 0xfffffff0, 13, tdat)
	TEST_LD_OP(15, lb, 0x0000000f, 14, tdat)
	TEST_LD_OP(16, lb, 0xfffffff0, 15, tdat)
	TEST_LD_OP(17, lb, 0xfffffff0, -1, tdat_end)
	TEST_LD_OP(18, lb, 0xfffffff0, -3, tdat_end)
	TEST_LD_OP(19, lb, 0x0000000f, -5, tdat_end)
	TEST_LD_OP(20, lb, 0x0000000f, -7, tdat_end)
	TEST_LD_OP(21, lb, 0xffffffff, -9, tdat_end)
	TEST_LD_OP(22, lb, 0xffffffff, -11, tdat_end)
	TEST_LD_OP(23, lb, 0x00000000, -13, tdat_end)
	TEST_LD_OP(24, lb, 0x00000000, -15, tdat_end)

	TEST_LD_DEST_BYPASS(25, 0, lb, 0x00000000, 4, tdat)
	TEST_LD_DEST_BYPASS(26, 1, lb, 0x00000000, 4, tdat)
	TEST_LD_DEST_BYPASS(27, 2, lb, 0x00000000, 4, tdat)
	TEST_LD_SRC_BYPASS(28, 0, lb, 0xfffffff0, 8, tdat)
	TEST_LD_SRC_BYPASS(29, 1, lb, 0xfffffff0, 8, tdat)
	TEST_LD_SRC_BYPASS(30, 2, lb, 0xfffffff0, 8, tdat)
	TEST_CASE(31, x0, 0, la a0, tdat; lb x0, 0(a0))
	TEST_CASE(32, a3, 0x00000010, la a0, tdat; lb a2, 12(a0); addi a3, a2, 1)

	TEST_END

	.data
	.balign 16
tdat:
	.word 0x00ff00ff
	.word 0xff00ff00
	.word 0x0ff00ff0
	.word 0xf00ff00f
tdat_end:
