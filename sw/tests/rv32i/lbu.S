/* lbu: LBU, zero-extended byte loads */

#include "test.h"

	TEST_BEGIN

	TEST_LD_OP(1, lbu, 0x000000ff, 0, tdat)
	TEST_LD_OP(2, lbu, 0x00000000, 1, tdat)
	TEST_LD_OP(3, lbu, 0x000000ff, 2, tdat)
	TEST_LD_OP(4, lbu, 0x00000000, 3, tdat)
	TEST_LD_OP(5, lbu, 0x00000000, 4, tdat)
	TEST_LD_OP(6, lbu, 0x000000ff, 5, tdat)
	TEST_LD_OP(7, lbu, 0x00000000, 6, tdat)
	TEST_LD_OP(8, lbu, 0x000000ff, 7, tdat)
	TEST_LD_OP(9, lbu, 0x000000f0, 8, tdat)
	TEST_LD_OP(10, lbu, 0x0000000f, 9, tdat)
	TEST_LD_OP(11, lbu, 0x000000f0, 10, tdat)
	TEST_LD_OP(12, lbu, 0x0000000f, 11, tdat)
	TEST_LD_OP(13, lbu, 0x0000000f, 12, tdat)
	TEST_LD_OP(14, lbu, 0x000000f0, 13, tdat)
	TEST_LD_OP(15, lbu, 0x0000000f, 14, tdat)
	TEST_LD_OP(16, lbu, 0x000000f0, 15, tdat)
	TEST_LD_OP(17, lbu, 0x000000f0, -1, tdat_end)
	TEST_LD_OP(18, lbu, 0x000000f0, -3, tdat_end)
	TEST_LD_OP(19, lbu, 0x0000000f, -5, tdat_end)
	TEST_LD_OP(20, lbu, 0x0000000f, -7, tdat_end)
	TEST_LD_OP(21, lbu, 0x000000ff, -9, tdat_end)
	TEST_LD_OP(22, lbu, 0x000000ff, -11, tdat_end)
	TEST_LD_OP(23, lbu, 0x00000000, -13, tdat_end)
	TEST_LD_OP(24, lbu, 0x00000000, -15, tdat_end)

	TEST_LD_DEST_BYPASS(25, 0, lbu, 0x00000000, 4, tdat)
	TEST_LD_DEST_BYPASS(26, 1, lbu, 0x00000000, 4, tdat)
	TEST_LD_DEST_BYPASS(27, 2, lbu, 0x00000000, 4, tdat)
	TEST_LD_SRC_BYPASS(28, 0, lbu, 0x000000f0, 8, tdat)
	TEST_LD_SRC_BYPASS(29, 1, lbu, 0x000000f0, 8, tdat)
	TEST_LD_SRC_BYPASS(30, 2, lbu, 0x000000f0, 8, tdat)
	TEST_CASE(31, x0, 0, la a0, tdat; lbu x0, 0(a0))
	TEST_CASE(32, a3, 0x00000010, la a0, tdat; lbu a2, 12(a0); addi a3, a2, 1)

	TEST_END

	.data
	.balign 16
tdat:
	.word 0x00ff00ff
	.word 0xff00ff00
	.word 0x0ff00ff0
	.word 0xf00ff00f
tdat_end:
