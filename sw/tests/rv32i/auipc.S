/* auipc: AUIPC, checked against the address of the instruction itself */

#include "test.h"

	TEST_BEGIN

	TEST_CASE(1, a2, 0x00000000,
		  la a0, 1f;
	1:	  auipc a1, 0;
		  sub a2, a1, a0)

	TEST_CASE(2, a2, 0x00001000,
		  la a0, 1f;
	1:	  auipc a1, 1;
		  sub a2, a1, a0)

	TEST_CASE(3, a2, 0xfffff000,
		  la a0, 1f;
	1:	  auipc a1, 0xfffff;
		  sub a2, a1, a0)

	TEST_CASE(4, a2, 0x80000000,
		  la a0, 1f;
	1:	  auipc a1, 0x80000;
		  sub a2, a1, a0)

	TEST_CASE(5, x0, 0, auipc x0, 0x12345)

	TEST_END
