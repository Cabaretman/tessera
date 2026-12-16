/* jalr: JALR, offset, bit 0 of the target cleared, rd == rs1 */

#include "test.h"

	TEST_BEGIN

	TEST_CASE(1, a2, 0,
		  la a0, 1f;
		  la t0, 2f;
		  jalr a1, t0, 0;
	1:	  j test_fail;
	2:	  sub a2, a1, a0)

	/* Non-zero offset, positive and negative. */
	TEST_CASE(2, a2, 7,
		  la t0, 1f;
		  jalr x0, t0, 8;
	1:	  j test_fail;
		  j test_fail;
		  li a2, 7)

	TEST_CASE(3, a2, 9,
		  la t0, 1f;
		  jalr x0, t0, -8;
		  j test_fail;
		  li a2, 9;
		  j 2f;
	1:	  j test_fail;
	2:	  nop)

	/* Target bit 0 is cleared. */
	TEST_CASE(4, a2, 5,
		  la t0, 1f;
		  jalr x0, t0, 1;
		  j test_fail;
	1:	  li a2, 5)

	TEST_CASE(5, a2, 6,
		  la t0, 1f;
		  addi t0, t0, 1;
		  jalr x0, t0, 0;
		  j test_fail;
	1:	  li a2, 6)

	/* rd == rs1: the target uses the old value. */
	TEST_CASE(6, a2, 0,
		  la a0, 2f;
		  la t0, 1f;
		  jalr t0, t0, 0;
	2:	  j test_fail;
	1:	  sub a2, t0, a0)

	/* Call and return. */
	TEST_CASE(7, a2, 42,
		  li a2, 0;
		  jal ra, 1f;
		  j 2f;
	1:	  li a2, 42;
		  ret;
	2:	  nop)

	TEST_END
