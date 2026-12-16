/* bge: BGE, signed */

#include "test.h"

	TEST_BEGIN

	TEST_BR_TAKEN(1, bge, 0x00000000, 0x00000000)
	TEST_BR_TAKEN(2, bge, 0x00000001, 0x00000001)
	TEST_BR_TAKEN(3, bge, 0xffffffff, 0xffffffff)
	TEST_BR_NOT_TAKEN(4, bge, 0x00000000, 0x00000001)
	TEST_BR_TAKEN(5, bge, 0x00000001, 0x00000000)
	TEST_BR_NOT_TAKEN(6, bge, 0xffffffff, 0x00000001)
	TEST_BR_TAKEN(7, bge, 0x00000001, 0xffffffff)
	TEST_BR_NOT_TAKEN(8, bge, 0xfffffffe, 0xffffffff)
	TEST_BR_TAKEN(9, bge, 0xffffffff, 0xfffffffe)
	TEST_BR_TAKEN(10, bge, 0x7fffffff, 0x80000000)
	TEST_BR_NOT_TAKEN(11, bge, 0x80000000, 0x7fffffff)
	TEST_BR_NOT_TAKEN(12, bge, 0xffffffff, 0x00000000)
	TEST_BR_TAKEN(13, bge, 0x00000000, 0xffffffff)
	TEST_BR_TAKEN(14, bge, 0x80000000, 0x80000000)

	TEST_END
