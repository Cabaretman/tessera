/* lhu: LHU, zero-extended halfword loads */

#include "test.h"

	TEST_BEGIN

	TEST_LD_OP(1, lhu, 0x000000ff, 0, tdat)
	TEST_LD_OP(2, lhu, 0x000000ff, 2, tdat)
	TEST_LD_OP(3, lhu, 0x0000ff00, 4, tdat)
	TEST_LD_OP(4, lhu, 0x0000ff00, 6, tdat)
	TEST_LD_OP(5, lhu, 0x00000ff0, 8, tdat)
	TEST_LD_OP(6, lhu, 0x00000ff0, 10, tdat)
	TEST_LD_OP(7, lhu, 0x0000f00f, 12, tdat)
	TEST_LD_OP(8, lhu, 0x0000f00f, 14, tdat)
	TEST_LD_OP(9, lhu, 0x0000f00f, -2, tdat_end)
	TEST_LD_OP(10, lhu, 0x00000ff0, -6, tdat_end)
	TEST_LD_OP(11, lhu, 0x0000ff00, -10, tdat_end)
	TEST_LD_OP(12, lhu, 0x000000ff, -14, tdat_end)

	TEST_LD_DEST_BYPASS(13, 0, lhu, 0x0000ff00, 4, tdat)
	TEST_LD_DEST_BYPASS(14, 1, lhu, 0x0000ff00, 4, tdat)
	TEST_LD_DEST_BYPASS(15, 2, lhu, 0x0000ff00, 4, tdat)
	TEST_LD_SRC_BYPASS(16, 0, lhu, 0x00000ff0, 8, tdat)
	TEST_LD_SRC_BYPASS(17, 1, lhu, 0x00000ff0, 8, tdat)
	TEST_LD_SRC_BYPASS(18, 2, lhu, 0x00000ff0, 8, tdat)
	TEST_CASE(19, x0, 0, la a0, tdat; lhu x0, 0(a0))
	TEST_CASE(20, a3, 0x0000f010, la a0, tdat; lhu a2, 12(a0); addi a3, a2, 1)

	TEST_END

	.data
	.balign 16
tdat:
	.word 0x00ff00ff
	.word 0xff00ff00
	.word 0x0ff00ff0
	.word 0xf00ff00f
tdat_end:
