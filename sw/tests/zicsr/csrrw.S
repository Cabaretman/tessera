/* csrrw: CSRRW/CSRRS/CSRRC and the immediate forms, on mscratch */

#include "test.h"

	TEST_BEGIN

	/* Old value to rd, new value from rs1. */
	TEST_CASE(1, a2, 0x00000000, li a0, 0x12345678; csrw mscratch, zero; \
		  csrrw a2, mscratch, a0)
	TEST_CASE(2, a2, 0x12345678, csrr a2, mscratch)
	TEST_CASE(3, a2, 0x12345678, li a0, 0x0f0f0f0f; csrrs a2, mscratch, a0)
	TEST_CASE(4, a2, 0x1f3f5f7f, csrr a2, mscratch)
	TEST_CASE(5, a2, 0x1f3f5f7f, li a0, 0x00ff00ff; csrrc a2, mscratch, a0)
	TEST_CASE(6, a2, 0x1f005f00, csrr a2, mscratch)

	/* Immediate forms; the immediate is zero-extended. */
	TEST_CASE(7, a2, 0x1f005f00, csrrwi a2, mscratch, 0x1f)
	TEST_CASE(8, a2, 0x0000001f, csrr a2, mscratch)
	TEST_CASE(9, a2, 0x0000001f, csrrci a2, mscratch, 0x05)
	TEST_CASE(10, a2, 0x0000001a, csrrsi a2, mscratch, 0x00)
	TEST_CASE(11, a2, 0x0000001a, csrr a2, mscratch)

	/* rd == rs1: the old value is read before rs1 is replaced. */
	TEST_CASE(12, a0, 0x0000001a, li a0, 0x55; csrrw a0, mscratch, a0)
	TEST_CASE(13, a2, 0x00000055, csrr a2, mscratch)

	/* x0 as rd still writes; x0 as rs1 to CSRRS/CSRRC does not. */
	TEST_CASE(14, a2, 0x00000066, li a0, 0x66; csrrw zero, mscratch, a0; \
		  csrr a2, mscratch)
	TEST_CASE(15, a2, 0x00000066, csrrc zero, mscratch, zero; \
		  csrr a2, mscratch)

	/* The value read is available to the next instructions. */
	TEST_CASE(16, a3, 0x00000067, csrr a2, mscratch; addi a3, a2, 1)
	TEST_CASE(17, a3, 0x00000067, csrr a2, mscratch; nop; addi a3, a2, 1)
	TEST_CASE(18, a3, 0x00000077, li a0, 0x77; csrw mscratch, a0; \
		  csrr a3, mscratch)
	TEST_CASE(19, a3, 0x00000078, csrr a2, mscratch; sw a2, -4(sp); \
		  lw a3, -4(sp); addi a3, a3, 1)

	/* Back-to-back accesses. */
	TEST_CASE(20, a2, 0x00000001, csrwi mscratch, 1; csrrsi a2, mscratch, 2; \
		  nop)
	TEST_CASE(21, a2, 0x00000003, csrrw a2, mscratch, zero)

	TEST_END
