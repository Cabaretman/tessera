/* blt: BLT, signed */

#include "test.h"

	TEST_BEGIN

	TEST_BR_NOT_TAKEN(1, blt, 0x00000000, 0x00000000)
	TEST_BR_NOT_TAKEN(2, blt, 0x00000001, 0x00000001)
	TEST_BR_NOT_TAKEN(3, blt, 0xffffffff, 0xffffffff)
	TEST_BR_TAKEN(4, blt, 0x00000000, 0x00000001)
	TEST_BR_NOT_TAKEN(5, blt, 0x00000001, 0x00000000)
	TEST_BR_TAKEN(6, blt, 0xffffffff, 0x00000001)
	TEST_BR_NOT_TAKEN(7, blt, 0x00000001, 0xffffffff)
	TEST_BR_TAKEN(8, blt, 0xfffffffe, 0xffffffff)
	TEST_BR_NOT_TAKEN(9, blt, 0xffffffff, 0xfffffffe)
	TEST_BR_NOT_TAKEN(10, blt, 0x7fffffff, 0x80000000)
	TEST_BR_TAKEN(11, blt, 0x80000000, 0x7fffffff)
	TEST_BR_TAKEN(12, blt, 0xffffffff, 0x00000000)
	TEST_BR_NOT_TAKEN(13, blt, 0x00000000, 0xffffffff)
	TEST_BR_NOT_TAKEN(14, blt, 0x80000000, 0x80000000)

	TEST_END
