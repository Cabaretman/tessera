/* sh: SH, checked by reading back with LH */

#include "test.h"

	TEST_BEGIN

	TEST_ST_OP(1, lh, sh, 0x000000aa, 0x000000aa, 0, tdat)
	TEST_ST_OP(2, lh, sh, 0x00000000, 0x00000000, 2, tdat)
	TEST_ST_OP(3, lh, sh, 0x000000a0, 0x000000a0, 4, tdat)
	TEST_ST_OP(4, lh, sh, 0x0000000a, 0x0000000a, 6, tdat)
	TEST_ST_OP(5, lh, sh, 0xffffffff, 0xffffffff, 8, tdat)
	TEST_ST_OP(6, lh, sh, 0x00005678, 0x12345678, 10, tdat)
	TEST_ST_OP(7, lh, sh, 0x00000080, 0x00000080, 12, tdat)
	TEST_ST_OP(8, lh, sh, 0x0000007f, 0x0000007f, 14, tdat)
	TEST_ST_OP(9, lh, sh, 0xffffbeef, 0xdeadbeef, 0, tdat)
	TEST_ST_OP(10, lh, sh, 0x00001234, 0x00001234, -2, tdat_end)
	TEST_ST_OP(11, lh, sh, 0xffffcdef, 0x89abcdef, -4, tdat_end)

	TEST_ST_SRC_BYPASS(12, 0, 0, lh, sh, 0x00005a66, 0x5a5a5a66, 0, tdat)
	TEST_ST_SRC_BYPASS(13, 0, 1, lh, sh, 0x00005a67, 0x5a5a5a67, 4, tdat)
	TEST_ST_SRC_BYPASS(14, 0, 2, lh, sh, 0x00005a68, 0x5a5a5a68, 8, tdat)
	TEST_ST_SRC_BYPASS(15, 1, 0, lh, sh, 0x00005a69, 0x5a5a5a69, 12, tdat)
	TEST_ST_SRC_BYPASS(16, 1, 1, lh, sh, 0x00005a6a, 0x5a5a5a6a, 0, tdat)
	TEST_ST_SRC_BYPASS(17, 2, 0, lh, sh, 0x00005a6b, 0x5a5a5a6b, 4, tdat)

	TEST_CASE(18, a2, 0x1122eeee, la a0, tdat; li a1, 0x11223344; sw a1, 0(a0); li a1, 0xffffeeee; sh a1, 0(a0); lw a2, 0(a0))
	TEST_CASE(19, a2, 0xeeee3344, la a0, tdat; li a1, 0x11223344; sw a1, 0(a0); li a1, 0xffffeeee; sh a1, 2(a0); lw a2, 0(a0))

	TEST_END

	.data
	.balign 16
tdat:
	.word 0xefefefef
	.word 0xefefefef
	.word 0xefefefef
	.word 0xefefefef
tdat_end:
