/* lui: LUI, including the sign bit and writes to x0 */

#include "test.h"

	TEST_BEGIN

	TEST_CASE(1, a2, 0x00000000, lui a2, 0x00000)
	TEST_CASE(2, a2, 0xfffff800, lui a2, 0xfffff; sra a2, a2, 1)
	TEST_CASE(3, a2, 0x000007ff, lui a2, 0x7ffff; sra a2, a2, 20)
	TEST_CASE(4, a2, 0xfffff800, lui a2, 0x80000; sra a2, a2, 20)
	TEST_CASE(5, a2, 0x12345000, lui a2, 0x12345)
	TEST_CASE(6, a2, 0x80000000, lui a2, 0x80000)
	TEST_CASE(7, x0, 0, lui x0, 0x80000)

	/* The low 12 bits are always cleared. */
	TEST_CASE(8, a2, 0xabcde000, li a2, -1; lui a2, 0xabcde)

	TEST_END
