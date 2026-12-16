/* jal: JAL, link value, forward and backward targets, rd = x0 */

#include "test.h"

	TEST_BEGIN

	/* Link register holds the address of the following instruction. */
	TEST_CASE(1, a2, 0,
		  la a0, 2f;
		  jal a1, 1f;
	2:	  j test_fail;
	1:	  sub a2, a1, a0)

	/* Instructions after the jump must not execute. */
	TEST_CASE(2, a2, 3,
		  li a2, 3;
		  jal x0, 1f;
		  li a2, 1;
		  li a2, 2;
	1:	  nop)

	/* Backward jump. */
	TEST_CASE(3, a2, 2,
		  li a2, 0;
		  j 2f;
	1:	  addi a2, a2, 1;
		  j 3f;
	2:	  addi a2, a2, 1;
		  jal x0, 1b;
	3:	  nop)

	/* Link written even when the jump target is the next instruction. */
	TEST_CASE(4, a2, 0,
		  la a0, 1f;
		  jal a1, 1f;
	1:	  sub a2, a1, a0)

	/* Link register consumed right away. */
	TEST_CASE(5, a2, 4,
		  jal a1, 1f;
	1:	  la a0, 1b;
		  sub a2, a1, a0;
		  addi a2, a2, 4)

	TEST_END
