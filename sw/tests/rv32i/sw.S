/* sw: SW */

#include "test.h"

	TEST_BEGIN

	TEST_ST_OP(1, lw, sw, 0x000000aa, 0x000000aa, 0, tdat)
	TEST_ST_OP(2, lw, sw, 0x00000000, 0x00000000, 4, tdat)
	TEST_ST_OP(3, lw, sw, 0x000000a0, 0x000000a0, 8, tdat)
	TEST_ST_OP(4, lw, sw, 0x0000000a, 0x0000000a, 12, tdat)
	TEST_ST_OP(5, lw, sw, 0xffffffff, 0xffffffff, 0, tdat)
	TEST_ST_OP(6, lw, sw, 0x12345678, 0x12345678, 4, tdat)
	TEST_ST_OP(7, lw, sw, 0x00000080, 0x00000080, 8, tdat)
	TEST_ST_OP(8, lw, sw, 0x0000007f, 0x0000007f, 12, tdat)
	TEST_ST_OP(9, lw, sw, 0xdeadbeef, 0xdeadbeef, 0, tdat)
	TEST_ST_OP(10, lw, sw, 0x00001234, 0x00001234, -4, tdat_end)
	TEST_ST_OP(11, lw, sw, 0x89abcdef, 0x89abcdef, -8, tdat_end)

	TEST_ST_SRC_BYPASS(12, 0, 0, lw, sw, 0x5a5a5a66, 0x5a5a5a66, 0, tdat)
	TEST_ST_SRC_BYPASS(13, 0, 1, lw, sw, 0x5a5a5a67, 0x5a5a5a67, 4, tdat)
	TEST_ST_SRC_BYPASS(14, 0, 2, lw, sw, 0x5a5a5a68, 0x5a5a5a68, 8, tdat)
	TEST_ST_SRC_BYPASS(15, 1, 0, lw, sw, 0x5a5a5a69, 0x5a5a5a69, 12, tdat)
	TEST_ST_SRC_BYPASS(16, 1, 1, lw, sw, 0x5a5a5a6a, 0x5a5a5a6a, 0, tdat)
	TEST_ST_SRC_BYPASS(17, 2, 0, lw, sw, 0x5a5a5a6b, 0x5a5a5a6b, 4, tdat)

	TEST_END

	.data
	.balign 16
tdat:
	.word 0xefefefef
	.word 0xefefefef
	.word 0xefefefef
	.word 0xefefefef
tdat_end:
