/* bne: BNE */

#include "test.h"

	TEST_BEGIN

	TEST_BR_NOT_TAKEN(1, bne, 0x00000000, 0x00000000)
	TEST_BR_NOT_TAKEN(2, bne, 0x00000001, 0x00000001)
	TEST_BR_NOT_TAKEN(3, bne, 0xffffffff, 0xffffffff)
	TEST_BR_TAKEN(4, bne, 0x00000000, 0x00000001)
	TEST_BR_TAKEN(5, bne, 0x00000001, 0x00000000)
	TEST_BR_TAKEN(6, bne, 0xffffffff, 0x00000001)
	TEST_BR_TAKEN(7, bne, 0x00000001, 0xffffffff)
	TEST_BR_TAKEN(8, bne, 0xfffffffe, 0xffffffff)
	TEST_BR_TAKEN(9, bne, 0xffffffff, 0xfffffffe)
	TEST_BR_TAKEN(10, bne, 0x7fffffff, 0x80000000)
	TEST_BR_TAKEN(11, bne, 0x80000000, 0x7fffffff)
	TEST_BR_TAKEN(12, bne, 0xffffffff, 0x00000000)
	TEST_BR_TAKEN(13, bne, 0x00000000, 0xffffffff)
	TEST_BR_NOT_TAKEN(14, bne, 0x80000000, 0x80000000)

	TEST_END
