/* xor: XOR */

#include "test.h"

	TEST_BEGIN

	TEST_RR_OP(1, xor, 0xf00ff00f, 0xff00ff00, 0x0f0f0f0f)
	TEST_RR_OP(2, xor, 0xff00ff00, 0x0ff00ff0, 0xf0f0f0f0)
	TEST_RR_OP(3, xor, 0x0ff00ff0, 0x00ff00ff, 0x0f0f0f0f)
	TEST_RR_OP(4, xor, 0x00ff00ff, 0xf00ff00f, 0xf0f0f0f0)
	TEST_RR_OP(5, xor, 0xffffffff, 0xffffffff, 0x00000000)
	TEST_RR_OP(6, xor, 0x00000000, 0xffffffff, 0xffffffff)

	TEST_RR_SRC1_EQ_DEST(7, xor, 0x0ff00ff0, 0x00ff00ff, 0x0f0f0f0f)
	TEST_RR_SRC2_EQ_DEST(8, xor, 0x0ff00ff0, 0x00ff00ff, 0x0f0f0f0f)
	TEST_RR_SRC12_EQ_DEST(9, xor, 0x00000000, 0x00ff00ff)

	TEST_RR_DEST_BYPASS(10, 0, xor, 0x0ff00ff0, 0x00ff00ff, 0x0f0f0f0f)
	TEST_RR_DEST_BYPASS(11, 1, xor, 0x0ff00ff0, 0x00ff00ff, 0x0f0f0f0f)
	TEST_RR_DEST_BYPASS(12, 2, xor, 0x0ff00ff0, 0x00ff00ff, 0x0f0f0f0f)
	TEST_RR_SRC_BYPASS(13, 0, 0, xor, 0x0ff00ff0, 0x00ff00ff, 0x0f0f0f0f)
	TEST_RR_SRC_BYPASS(14, 0, 1, xor, 0x0ff00ff0, 0x00ff00ff, 0x0f0f0f0f)
	TEST_RR_SRC_BYPASS(15, 0, 2, xor, 0x0ff00ff0, 0x00ff00ff, 0x0f0f0f0f)
	TEST_RR_SRC_BYPASS(16, 1, 0, xor, 0x0ff00ff0, 0x00ff00ff, 0x0f0f0f0f)
	TEST_RR_SRC_BYPASS(17, 1, 1, xor, 0x0ff00ff0, 0x00ff00ff, 0x0f0f0f0f)
	TEST_RR_SRC_BYPASS(18, 2, 0, xor, 0x0ff00ff0, 0x00ff00ff, 0x0f0f0f0f)

	TEST_RR_ZEROSRC1(19, xor, 0x00000055, 0x00000055)
	TEST_RR_ZEROSRC2(20, xor, 0x0000007f, 0x0000007f)
	TEST_RR_ZERODEST(21, xor, 0x00000010, 0x00000022)

	TEST_END
