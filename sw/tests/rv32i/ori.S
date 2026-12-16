/* ori: ORI, immediate sign-extended */

#include "test.h"

	TEST_BEGIN

	TEST_IMM_OP(1, ori, 0xffffff0f, 0xff00ff00, -241)
	TEST_IMM_OP(2, ori, 0x0ff00ff0, 0x0ff00ff0, 240)
	TEST_IMM_OP(3, ori, 0x00ff07ff, 0x00ff00ff, 1807)
	TEST_IMM_OP(4, ori, 0xf00ff0ff, 0xf00ff00f, 240)
	TEST_IMM_OP(5, ori, 0xffffffff, 0x00000000, -1)

	TEST_IMM_SRC1_EQ_DEST(6, ori, 0x00ff07ff, 0x00ff00ff, 1807)
	TEST_IMM_DEST_BYPASS(7, 0, ori, 0x00ff07ff, 0x00ff00ff, 1807)
	TEST_IMM_DEST_BYPASS(8, 1, ori, 0x00ff07ff, 0x00ff00ff, 1807)
	TEST_IMM_DEST_BYPASS(9, 2, ori, 0x00ff07ff, 0x00ff00ff, 1807)
	TEST_IMM_SRC_BYPASS(10, 0, ori, 0x00ff07ff, 0x00ff00ff, 1807)
	TEST_IMM_SRC_BYPASS(11, 1, ori, 0x00ff07ff, 0x00ff00ff, 1807)
	TEST_IMM_SRC_BYPASS(12, 2, ori, 0x00ff07ff, 0x00ff00ff, 1807)

	TEST_IMM_ZEROSRC1(13, ori, 0x00000055, 85)
	TEST_IMM_ZERODEST(14, ori, 0x00000021, 51)

	TEST_END
