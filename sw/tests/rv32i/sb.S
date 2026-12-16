/* sb: SB, checked by reading back with LB */

#include "test.h"

	TEST_BEGIN

	TEST_ST_OP(1, lb, sb, 0xffffffaa, 0x000000aa, 0, tdat)
	TEST_ST_OP(2, lb, sb, 0x00000000, 0x00000000, 1, tdat)
	TEST_ST_OP(3, lb, sb, 0xffffffa0, 0x000000a0, 2, tdat)
	TEST_ST_OP(4, lb, sb, 0x0000000a, 0x0000000a, 3, tdat)
	TEST_ST_OP(5, lb, sb, 0xffffffff, 0xffffffff, 4, tdat)
	TEST_ST_OP(6, lb, sb, 0x00000078, 0x12345678, 5, tdat)
	TEST_ST_OP(7, lb, sb, 0xffffff80, 0x00000080, 6, tdat)
	TEST_ST_OP(8, lb, sb, 0x0000007f, 0x0000007f, 7, tdat)
	TEST_ST_OP(9, lb, sb, 0xffffffef, 0xdeadbeef, 8, tdat)
	TEST_ST_OP(10, lb, sb, 0x00000034, 0x00001234, -1, tdat_end)
	TEST_ST_OP(11, lb, sb, 0xffffffef, 0x89abcdef, -2, tdat_end)

	TEST_ST_SRC_BYPASS(12, 0, 0, lb, sb, 0x00000066, 0x5a5a5a66, 0, tdat)
	TEST_ST_SRC_BYPASS(13, 0, 1, lb, sb, 0x00000067, 0x5a5a5a67, 4, tdat)
	TEST_ST_SRC_BYPASS(14, 0, 2, lb, sb, 0x00000068, 0x5a5a5a68, 8, tdat)
	TEST_ST_SRC_BYPASS(15, 1, 0, lb, sb, 0x00000069, 0x5a5a5a69, 12, tdat)
	TEST_ST_SRC_BYPASS(16, 1, 1, lb, sb, 0x0000006a, 0x5a5a5a6a, 0, tdat)
	TEST_ST_SRC_BYPASS(17, 2, 0, lb, sb, 0x0000006b, 0x5a5a5a6b, 4, tdat)

	TEST_CASE(18, a2, 0x112233ee, la a0, tdat; li a1, 0x11223344; sw a1, 0(a0); li a1, 0xffffffee; sb a1, 0(a0); lw a2, 0(a0))
	TEST_CASE(19, a2, 0x1122ee44, la a0, tdat; li a1, 0x11223344; sw a1, 0(a0); li a1, 0xffffffee; sb a1, 1(a0); lw a2, 0(a0))
	TEST_CASE(20, a2, 0x11ee3344, la a0, tdat; li a1, 0x11223344; sw a1, 0(a0); li a1, 0xffffffee; sb a1, 2(a0); lw a2, 0(a0))
	TEST_CASE(21, a2, 0xee223344, la a0, tdat; li a1, 0x11223344; sw a1, 0(a0); li a1, 0xffffffee; sb a1, 3(a0); lw a2, 0(a0))

	TEST_END

	.data
	.balign 16
tdat:
	.word 0xefefefef
	.word 0xefefefef
	.word 0xefefefef
	.word 0xefefefef
tdat_end:
