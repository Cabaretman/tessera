/* mepc, mcause, mtval: trap CSRs, written directly here */

#include "test.h"

	TEST_BEGIN

	/* mepc: no compressed instructions, so bits [1:0] read zero. */
	TEST_CASE(1, a2, 0x12345674, li a0, 0x12345677; csrw mepc, a0; \
		  csrr a2, mepc)
	TEST_CASE(2, a2, 0xfffffffc, li a0, -1; csrw mepc, a0; csrr a2, mepc)
	TEST_CASE(3, a2, 0x00000000, csrw mepc, zero; csrr a2, mepc)

	/* mcause and mtval hold any value. */
	TEST_CASE(4, a2, 0x8000000b, li a0, 0x8000000b; csrw mcause, a0; \
		  csrr a2, mcause)
	TEST_CASE(5, a2, 0x00000002, csrwi mcause, 2; csrr a2, mcause)
	TEST_CASE(6, a2, 0xdeadbeef, li a0, 0xdeadbeef; csrw mtval, a0; \
		  csrr a2, mtval)
	TEST_CASE(7, a2, 0x00000000, csrw mtval, zero; csrr a2, mtval)

	TEST_END
