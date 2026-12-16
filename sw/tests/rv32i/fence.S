/* fence: FENCE and FENCE.I execute and order memory on a single hart */

#include "test.h"

	TEST_BEGIN

	TEST_CASE(1, a2, 0x0badf00d,
		  la a0, tdat;
		  li a1, 0x0badf00d;
		  sw a1, 0(a0);
		  fence;
		  lw a2, 0(a0))

	TEST_CASE(2, a2, 0x1234,
		  la a0, tdat;
		  li a1, 0x1234;
		  sw a1, 4(a0);
		  fence rw, rw;
		  fence r, r;
		  fence w, w;
		  fence iorw, iorw;
		  lw a2, 4(a0))

	/*
	 * Patch an instruction and run it after FENCE.I. The slot starts as
	 * "li a2, 1" and is rewritten to "li a2, 2".
	 */
	TEST_CASE(3, a2, 2,
		  la a0, 1f;
		  li a1, 0x00200613;
		  sw a1, 0(a0);
		  fence.i;
		  nop;
	1:	  li a2, 1)

	TEST_CASE(4, x0, 0, fence.i)

	TEST_END

	.data
	.balign 16
tdat:
	.word 0
	.word 0
