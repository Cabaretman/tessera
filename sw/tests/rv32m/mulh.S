/* mulh: MULH, high word, signed x signed */

#include "test.h"

	TEST_BEGIN

	TEST_RR_OP(1, mulh, 0x00000000, 0x00000000, 0x00000000)
	TEST_RR_OP(2, mulh, 0x00000000, 0x00000001, 0x00000001)
	TEST_RR_OP(3, mulh, 0x00000000, 0x00000003, 0x00000007)
	TEST_RR_OP(4, mulh, 0x00000000, 0x00000000, 0xffff8000)
	TEST_RR_OP(5, mulh, 0x00000000, 0x80000000, 0x00000000)
	TEST_RR_OP(6, mulh, 0x00004000, 0x80000000, 0xffff8000)
	TEST_RR_OP(7, mulh, 0xffff0081, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_OP(8, mulh, 0xffff0081, 0x0002fe7d, 0xaaaaaaab)
	TEST_RR_OP(9, mulh, 0x00010000, 0xff000000, 0xff000000)
	TEST_RR_OP(10, mulh, 0x00000000, 0xffffffff, 0xffffffff)
	TEST_RR_OP(11, mulh, 0xffffffff, 0xffffffff, 0x00000001)
	TEST_RR_OP(12, mulh, 0xffffffff, 0x00000001, 0xffffffff)
	TEST_RR_OP(13, mulh, 0x3fffffff, 0x7fffffff, 0x7fffffff)
	TEST_RR_OP(14, mulh, 0x40000000, 0x80000000, 0x80000000)
	TEST_RR_OP(15, mulh, 0xc0000000, 0x80000000, 0x7fffffff)
	TEST_RR_OP(16, mulh, 0xc0000000, 0x7fffffff, 0x80000000)
	TEST_RR_OP(17, mulh, 0x00000000, 0x0000ffff, 0x0000ffff)
	TEST_RR_OP(18, mulh, 0x00000001, 0x00010000, 0x00010000)
	TEST_RR_OP(19, mulh, 0xffff0004, 0xfffe0001, 0x7ffe0003)

	TEST_RR_SRC1_EQ_DEST(20, mulh, 0xffff0081, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC2_EQ_DEST(21, mulh, 0xffff0081, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC12_EQ_DEST(22, mulh, 0x1c71c71c, 0xaaaaaaab)

	TEST_RR_DEST_BYPASS(23, 0, mulh, 0xffff0081, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_DEST_BYPASS(24, 1, mulh, 0xffff0081, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_DEST_BYPASS(25, 2, mulh, 0xffff0081, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(26, 0, 0, mulh, 0xffff0081, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(27, 0, 1, mulh, 0xffff0081, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(28, 0, 2, mulh, 0xffff0081, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(29, 1, 0, mulh, 0xffff0081, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(30, 1, 1, mulh, 0xffff0081, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(31, 2, 0, mulh, 0xffff0081, 0xaaaaaaab, 0x0002fe7d)

	TEST_RR_ZEROSRC1(32, mulh, 0x00000000, 0x00000055)
	TEST_RR_ZEROSRC2(33, mulh, 0x00000000, 0xffffffff)
	TEST_RR_ZERODEST(34, mulh, 0x00000021, 0x00000022)

	TEST_END
