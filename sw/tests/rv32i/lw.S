/* lw: LW */

#include "test.h"

	TEST_BEGIN

	TEST_LD_OP(1, lw, 0x00ff00ff, 0, tdat)
	TEST_LD_OP(2, lw, 0xff00ff00, 4, tdat)
	TEST_LD_OP(3, lw, 0x0ff00ff0, 8, tdat)
	TEST_LD_OP(4, lw, 0xf00ff00f, 12, tdat)
	TEST_LD_OP(5, lw, 0xf00ff00f, -4, tdat_end)
	TEST_LD_OP(6, lw, 0x0ff00ff0, -8, tdat_end)
	TEST_LD_OP(7, lw, 0xff00ff00, -12, tdat_end)
	TEST_LD_OP(8, lw, 0x00ff00ff, -16, tdat_end)

	TEST_LD_DEST_BYPASS(9, 0, lw, 0xff00ff00, 4, tdat)
	TEST_LD_DEST_BYPASS(10, 1, lw, 0xff00ff00, 4, tdat)
	TEST_LD_DEST_BYPASS(11, 2, lw, 0xff00ff00, 4, tdat)
	TEST_LD_SRC_BYPASS(12, 0, lw, 0x0ff00ff0, 8, tdat)
	TEST_LD_SRC_BYPASS(13, 1, lw, 0x0ff00ff0, 8, tdat)
	TEST_LD_SRC_BYPASS(14, 2, lw, 0x0ff00ff0, 8, tdat)
	TEST_CASE(15, x0, 0, la a0, tdat; lw x0, 0(a0))
	TEST_CASE(16, a3, 0xf00ff010, la a0, tdat; lw a2, 12(a0); addi a3, a2, 1)

	TEST_END

	.data
	.balign 16
tdat:
	.word 0x00ff00ff
	.word 0xff00ff00
	.word 0x0ff00ff0
	.word 0xf00ff00f
tdat_end:
