/* mstatus: MIE and MPIE writable, MPP fixed to M, everything else zero */

#include "test.h"

	TEST_BEGIN

	TEST_CASE(1, a2, 0x00001800, csrw mstatus, zero; csrr a2, mstatus)
	TEST_CASE(2, a2, 0x00001888, li a0, -1; csrw mstatus, a0; \
		  csrr a2, mstatus)
	TEST_CASE(3, a2, 0x00001880, csrci mstatus, 0x8; csrr a2, mstatus)
	TEST_CASE(4, a2, 0x00001888, csrsi mstatus, 0x8; csrr a2, mstatus)
	TEST_CASE(5, a2, 0x00001808, li a0, 0x80; csrc mstatus, a0; \
		  csrr a2, mstatus)
	/* Writing MPP to U or S leaves it at M. */
	TEST_CASE(6, a2, 0x00001800, csrw mstatus, zero; csrr a2, mstatus)
	TEST_CASE(7, a2, 0x00001800, li a0, 0x00000800; csrw mstatus, a0; \
		  csrr a2, mstatus)

	/* mstatush exists and reads zero. */
	TEST_CASE(8, a2, 0x00000000, li a0, -1; csrw mstatush, a0; \
		  csrr a2, mstatush)

	TEST_END
