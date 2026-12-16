/* andi: ANDI, immediate sign-extended */

#include "test.h"

	TEST_BEGIN

	TEST_IMM_OP(1, andi, 0xff00ff00, 0xff00ff00, -241)
	TEST_IMM_OP(2, andi, 0x000000f0, 0x0ff00ff0, 240)
	TEST_IMM_OP(3, andi, 0x0000000f, 0x00ff00ff, 1807)
	TEST_IMM_OP(4, andi, 0x00000000, 0xf00ff00f, 240)
	TEST_IMM_OP(5, andi, 0xffffffff, 0xffffffff, -1)
	TEST_IMM_OP(6, andi, 0x000007ff, 0xffffffff, 2047)

	TEST_IMM_SRC1_EQ_DEST(7, andi, 0x0000000f, 0x00ff00ff, 1807)
	TEST_IMM_DEST_BYPASS(8, 0, andi, 0x0000000f, 0x00ff00ff, 1807)
	TEST_IMM_DEST_BYPASS(9, 1, andi, 0x0000000f, 0x00ff00ff, 1807)
	TEST_IMM_DEST_BYPASS(10, 2, andi, 0x0000000f, 0x00ff00ff, 1807)
	TEST_IMM_SRC_BYPASS(11, 0, andi, 0x0000000f, 0x00ff00ff, 1807)
	TEST_IMM_SRC_BYPASS(12, 1, andi, 0x0000000f, 0x00ff00ff, 1807)
	TEST_IMM_SRC_BYPASS(13, 2, andi, 0x0000000f, 0x00ff00ff, 1807)

	TEST_IMM_ZEROSRC1(14, andi, 0x00000000, 85)
	TEST_IMM_ZERODEST(15, andi, 0x00000021, 51)

	TEST_END
