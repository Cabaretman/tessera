/* xori: XORI, immediate sign-extended */

#include "test.h"

	TEST_BEGIN

	TEST_IMM_OP(1, xori, 0xff00f00f, 0x00ff0f00, -241)
	TEST_IMM_OP(2, xori, 0x0ff00f00, 0x0ff00ff0, 240)
	TEST_IMM_OP(3, xori, 0x00ff0ff0, 0x00ff08ff, 1807)
	TEST_IMM_OP(4, xori, 0xf00ff0ff, 0xf00ff00f, 240)
	TEST_IMM_OP(5, xori, 0x00000000, 0xffffffff, -1)

	TEST_IMM_SRC1_EQ_DEST(6, xori, 0x00ff0ff0, 0x00ff08ff, 1807)
	TEST_IMM_DEST_BYPASS(7, 0, xori, 0x00ff0ff0, 0x00ff08ff, 1807)
	TEST_IMM_DEST_BYPASS(8, 1, xori, 0x00ff0ff0, 0x00ff08ff, 1807)
	TEST_IMM_DEST_BYPASS(9, 2, xori, 0x00ff0ff0, 0x00ff08ff, 1807)
	TEST_IMM_SRC_BYPASS(10, 0, xori, 0x00ff0ff0, 0x00ff08ff, 1807)
	TEST_IMM_SRC_BYPASS(11, 1, xori, 0x00ff0ff0, 0x00ff08ff, 1807)
	TEST_IMM_SRC_BYPASS(12, 2, xori, 0x00ff0ff0, 0x00ff08ff, 1807)

	TEST_IMM_ZEROSRC1(13, xori, 0x00000055, 85)
	TEST_IMM_ZERODEST(14, xori, 0x00000021, 51)

	TEST_END
