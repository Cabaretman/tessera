/* misa: RV32 with I and M; writes are ignored */

#include "test.h"

	TEST_BEGIN

	TEST_CASE(1, a2, 0x40001100, csrr a2, misa)
	TEST_CASE(2, a2, 0x40001100, csrw misa, zero; csrr a2, misa)
	TEST_CASE(3, a2, 0x40001100, li a0, -1; csrw misa, a0; csrr a2, misa)

	TEST_END
