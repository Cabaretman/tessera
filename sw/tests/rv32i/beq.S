/* beq: BEQ */

#include "test.h"

	TEST_BEGIN

	TEST_BR_TAKEN(1, beq, 0x00000000, 0x00000000)
	TEST_BR_TAKEN(2, beq, 0x00000001, 0x00000001)
	TEST_BR_TAKEN(3, beq, 0xffffffff, 0xffffffff)
	TEST_BR_NOT_TAKEN(4, beq, 0x00000000, 0x00000001)
	TEST_BR_NOT_TAKEN(5, beq, 0x00000001, 0x00000000)
	TEST_BR_NOT_TAKEN(6, beq, 0xffffffff, 0x00000001)
	TEST_BR_NOT_TAKEN(7, beq, 0x00000001, 0xffffffff)
	TEST_BR_NOT_TAKEN(8, beq, 0xfffffffe, 0xffffffff)
	TEST_BR_NOT_TAKEN(9, beq, 0xffffffff, 0xfffffffe)
	TEST_BR_NOT_TAKEN(10, beq, 0x7fffffff, 0x80000000)
	TEST_BR_NOT_TAKEN(11, beq, 0x80000000, 0x7fffffff)
	TEST_BR_NOT_TAKEN(12, beq, 0xffffffff, 0x00000000)
	TEST_BR_NOT_TAKEN(13, beq, 0x00000000, 0xffffffff)
	TEST_BR_TAKEN(14, beq, 0x80000000, 0x80000000)

	TEST_END
