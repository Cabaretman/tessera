/* mulhu: MULHU, high word, unsigned x unsigned */

#include "test.h"

	TEST_BEGIN

	TEST_RR_OP(1, mulhu, 0x00000000, 0x00000000, 0x00000000)
	TEST_RR_OP(2, mulhu, 0x00000000, 0x00000001, 0x00000001)
	TEST_RR_OP(3, mulhu, 0x00000000, 0x00000003, 0x00000007)
	TEST_RR_OP(4, mulhu, 0x00000000, 0x00000000, 0xffff8000)
	TEST_RR_OP(5, mulhu, 0x00000000, 0x80000000, 0x00000000)
	TEST_RR_OP(6, mulhu, 0x7fffc000, 0x80000000, 0xffff8000)
	TEST_RR_OP(7, mulhu, 0x0001fefe, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_OP(8, mulhu, 0x0001fefe, 0x0002fe7d, 0xaaaaaaab)
	TEST_RR_OP(9, mulhu, 0xfe010000, 0xff000000, 0xff000000)
	TEST_RR_OP(10, mulhu, 0xfffffffe, 0xffffffff, 0xffffffff)
	TEST_RR_OP(11, mulhu, 0x00000000, 0xffffffff, 0x00000001)
	TEST_RR_OP(12, mulhu, 0x00000000, 0x00000001, 0xffffffff)
	TEST_RR_OP(13, mulhu, 0x3fffffff, 0x7fffffff, 0x7fffffff)
	TEST_RR_OP(14, mulhu, 0x40000000, 0x80000000, 0x80000000)
	TEST_RR_OP(15, mulhu, 0x3fffffff, 0x80000000, 0x7fffffff)
	TEST_RR_OP(16, mulhu, 0x3fffffff, 0x7fffffff, 0x80000000)
	TEST_RR_OP(17, mulhu, 0x00000000, 0x0000ffff, 0x0000ffff)
	TEST_RR_OP(18, mulhu, 0x00000001, 0x00010000, 0x00010000)
	TEST_RR_OP(19, mulhu, 0x7ffd0007, 0xfffe0001, 0x7ffe0003)

	TEST_RR_SRC1_EQ_DEST(20, mulhu, 0x0001fefe, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC2_EQ_DEST(21, mulhu, 0x0001fefe, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC12_EQ_DEST(22, mulhu, 0x71c71c72, 0xaaaaaaab)

	TEST_RR_DEST_BYPASS(23, 0, mulhu, 0x0001fefe, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_DEST_BYPASS(24, 1, mulhu, 0x0001fefe, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_DEST_BYPASS(25, 2, mulhu, 0x0001fefe, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(26, 0, 0, mulhu, 0x0001fefe, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(27, 0, 1, mulhu, 0x0001fefe, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(28, 0, 2, mulhu, 0x0001fefe, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(29, 1, 0, mulhu, 0x0001fefe, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(30, 1, 1, mulhu, 0x0001fefe, 0xaaaaaaab, 0x0002fe7d)
	TEST_RR_SRC_BYPASS(31, 2, 0, mulhu, 0x0001fefe, 0xaaaaaaab, 0x0002fe7d)

	TEST_RR_ZEROSRC1(32, mulhu, 0x00000000, 0x00000055)
	TEST_RR_ZEROSRC2(33, mulhu, 0x00000000, 0xffffffff)
	TEST_RR_ZERODEST(34, mulhu, 0x00000021, 0x00000022)

	TEST_END
