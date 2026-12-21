/* mul: MUL, low word of the product */

#include "test.h"

	TEST_BEGIN

	TEST_RR_OP(1, mul, 0x00000000, 0x00000000, 0x00000000)
	TEST_RR_OP(2, mul, 0x00000001, 0x00000001, 0x00000001)
	TEST_RR_OP(3, mul, 0x00000015, 0x00000003, 0x00000007)
	TEST_RR_OP(4, mul, 0x00000000, 0x00000000, 0xffff8000)
	TEST_RR_OP(5, mul, 0x00000000, 0x80000000, 0x00000000)
	TEST_RR_OP(6, mul, 0x00000000, 0x80000000, 0xffff8000)
	TEST_RR_OP(7, mul, 0x0000ff7f, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_OP(8, mul, 0x0000ff7f, 0x0002fe7d, 0xaaaaaaab)
	TEST_RR_OP(9, mul, 0x00000000, 0xff000000, 0xff000000)
	TEST_RR_OP(10, mul, 0x00000001, 0xffffffff, 0xffffffff)
	TEST_RR_OP(11, mul, 0xffffffff, 0xffffffff, 0x00000001)
	TEST_RR_OP(12, mul, 0xffffffff, 0x00000001, 0xffffffff)
	TEST_RR_OP(13, mul, 0x00000001, 0x7fffffff, 0x7fffffff)
	TEST_RR_OP(14, mul, 0x00000000, 0x80000000, 0x80000000)
	TEST_RR_OP(15, mul, 0x80000000, 0x80000000, 0x7fffffff)
	TEST_RR_OP(16, mul, 0x80000000, 0x7fffffff, 0x80000000)
	TEST_RR_OP(17, mul, 0xfffe0001, 0x0000ffff, 0x0000ffff)
	TEST_RR_OP(18, mul, 0x00000000, 0x00010000, 0x00010000)
	TEST_RR_OP(19, mul, 0x7ff80003, 0xfffe0001, 0x7ffe0003)

	TEST_RR_SRC1_EQ_DEST(20, mul, 0x0000ff7f, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC2_EQ_DEST(21, mul, 0x0000ff7f, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC12_EQ_DEST(22, mul, 0x38e38e39, 0xaaaaaaab)

	TEST_RR_DEST_BYPASS(23, 0, mul, 0x0000ff7f, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_DEST_BYPASS(24, 1, mul, 0x0000ff7f, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_DEST_BYPASS(25, 2, mul, 0x0000ff7f, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(26, 0, 0, mul, 0x0000ff7f, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(27, 0, 1, mul, 0x0000ff7f, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(28, 0, 2, mul, 0x0000ff7f, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(29, 1, 0, mul, 0x0000ff7f, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(30, 1, 1, mul, 0x0000ff7f, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(31, 2, 0, mul, 0x0000ff7f, 0xaaaaaaab, 0x0002fe7d)

	TEST_RR_ZEROSRC1(32, mul, 0x00000000, 0x00000055)
	TEST_RR_ZEROSRC2(33, mul, 0x00000000, 0xffffffff)
	TEST_RR_ZERODEST(34, mul, 0x00000021, 0x00000022)

	TEST_END
