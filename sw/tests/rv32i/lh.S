/* lh: LH, sign-extended halfword loads */

#include "test.h"

	TEST_BEGIN

	TEST_LD_OP(1, lh, 0x000000ff, 0, tdat)
	TEST_LD_OP(2, lh, 0x000000ff, 2, tdat)
	TEST_LD_OP(3, lh, 0xffffff00, 4, tdat)
	TEST_LD_OP(4, lh, 0xffffff00, 6, tdat)
	TEST_LD_OP(5, lh, 0x00000ff0, 8, tdat)
	TEST_LD_OP(6, lh, 0x00000ff0, 10, tdat)
	TEST_LD_OP(7, lh, 0xfffff00f, 12, tdat)
	TEST_LD_OP(8, lh, 0xfffff00f, 14, tdat)
	TEST_LD_OP(9, lh, 0xfffff00f, -2, tdat_end)
	TEST_LD_OP(10, lh, 0x00000ff0, -6, tdat_end)
	TEST_LD_OP(11, lh, 0xffffff00, -10, tdat_end)
	TEST_LD_OP(12, lh, 0x000000ff, -14, tdat_end)

	TEST_LD_DEST_BYPASS(13, 0, lh, 0xffffff00, 4, tdat)
	TEST_LD_DEST_BYPASS(14, 1, lh, 0xffffff00, 4, tdat)
	TEST_LD_DEST_BYPASS(15, 2, lh, 0xffffff00, 4, tdat)
	TEST_LD_SRC_BYPASS(16, 0, lh, 0x00000ff0, 8, tdat)
	TEST_LD_SRC_BYPASS(17, 1, lh, 0x00000ff0, 8, tdat)
	TEST_LD_SRC_BYPASS(18, 2, lh, 0x00000ff0, 8, tdat)
	TEST_CASE(19, x0, 0, la a0, tdat; lh x0, 0(a0))
	TEST_CASE(20, a3, 0xfffff010, la a0, tdat; lh a2, 12(a0); addi a3, a2, 1)

	TEST_END

	.data
	.balign 16
tdat:
	.word 0x00ff00ff
	.word 0xff00ff00
	.word 0x0ff00ff0
	.word 0xf00ff00f
tdat_end:
