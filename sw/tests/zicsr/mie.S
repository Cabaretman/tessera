/* mie: MSIE, MTIE and MEIE writable; mip: read-only, no interrupt pending */

#include "test.h"

	TEST_BEGIN

	TEST_CASE(1, a2, 0x00000000, csrw mie, zero; csrr a2, mie)
	TEST_CASE(2, a2, 0x00000888, li a0, -1; csrw mie, a0; csrr a2, mie)
	TEST_CASE(3, a2, 0x00000808, li a0, 0x80; csrc mie, a0; csrr a2, mie)
	TEST_CASE(4, a2, 0x00000000, csrw mie, zero; csrr a2, mie)

	/* No interrupt line is driven in these runs. */
	TEST_CASE(5, a2, 0x00000000, csrr a2, mip)
	TEST_CASE(6, a2, 0x00000000, li a0, -1; csrw mip, a0; csrr a2, mip)

	TEST_END
