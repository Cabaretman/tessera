/* bltu: BLTU, unsigned */

#include "test.h"

	TEST_BEGIN

	TEST_BR_NOT_TAKEN(1, bltu, 0x00000000, 0x00000000)
	TEST_BR_NOT_TAKEN(2, bltu, 0x00000001, 0x00000001)
	TEST_BR_NOT_TAKEN(3, bltu, 0xffffffff, 0xffffffff)
	TEST_BR_TAKEN(4, bltu, 0x00000000, 0x00000001)
	TEST_BR_NOT_TAKEN(5, bltu, 0x00000001, 0x00000000)
	TEST_BR_NOT_TAKEN(6, bltu, 0xffffffff, 0x00000001)
	TEST_BR_TAKEN(7, bltu, 0x00000001, 0xffffffff)
	TEST_BR_TAKEN(8, bltu, 0xfffffffe, 0xffffffff)
	TEST_BR_NOT_TAKEN(9, bltu, 0xffffffff, 0xfffffffe)
	TEST_BR_TAKEN(10, bltu, 0x7fffffff, 0x80000000)
	TEST_BR_NOT_TAKEN(11, bltu, 0x80000000, 0x7fffffff)
	TEST_BR_NOT_TAKEN(12, bltu, 0xffffffff, 0x00000000)
	TEST_BR_TAKEN(13, bltu, 0x00000000, 0xffffffff)
	TEST_BR_NOT_TAKEN(14, bltu, 0x80000000, 0x80000000)

	TEST_END
