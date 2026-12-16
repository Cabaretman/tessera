/* bgeu: BGEU, unsigned */

#include "test.h"

	TEST_BEGIN

	TEST_BR_TAKEN(1, bgeu, 0x00000000, 0x00000000)
	TEST_BR_TAKEN(2, bgeu, 0x00000001, 0x00000001)
	TEST_BR_TAKEN(3, bgeu, 0xffffffff, 0xffffffff)
	TEST_BR_NOT_TAKEN(4, bgeu, 0x00000000, 0x00000001)
	TEST_BR_TAKEN(5, bgeu, 0x00000001, 0x00000000)
	TEST_BR_TAKEN(6, bgeu, 0xffffffff, 0x00000001)
	TEST_BR_NOT_TAKEN(7, bgeu, 0x00000001, 0xffffffff)
	TEST_BR_NOT_TAKEN(8, bgeu, 0xfffffffe, 0xffffffff)
	TEST_BR_TAKEN(9, bgeu, 0xffffffff, 0xfffffffe)
	TEST_BR_NOT_TAKEN(10, bgeu, 0x7fffffff, 0x80000000)
	TEST_BR_TAKEN(11, bgeu, 0x80000000, 0x7fffffff)
	TEST_BR_TAKEN(12, bgeu, 0xffffffff, 0x00000000)
	TEST_BR_NOT_TAKEN(13, bgeu, 0x00000000, 0xffffffff)
	TEST_BR_TAKEN(14, bgeu, 0x80000000, 0x80000000)

	TEST_END
