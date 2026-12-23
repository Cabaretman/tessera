/* mtvec: BASE writable, MODE direct or vectored, MODE[1] reads zero */

#include "test.h"

	TEST_BEGIN

	TEST_CASE(1, a2, 0x80000100, li a0, 0x80000100; csrw mtvec, a0; \
		  csrr a2, mtvec)
	TEST_CASE(2, a2, 0x80000101, li a0, 0x80000101; csrw mtvec, a0; \
		  csrr a2, mtvec)
	TEST_CASE(3, a2, 0x80000100, li a0, 0x80000102; csrw mtvec, a0; \
		  csrr a2, mtvec)
	TEST_CASE(4, a2, 0x80000101, li a0, 0x80000103; csrw mtvec, a0; \
		  csrr a2, mtvec)
	TEST_CASE(5, a2, 0xfffffffd, li a0, -1; csrw mtvec, a0; csrr a2, mtvec)
	TEST_CASE(6, a2, 0x00000000, csrw mtvec, zero; csrr a2, mtvec)

	TEST_END
