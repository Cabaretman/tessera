/* mcycle, minstret, their user aliases, time, and mcountinhibit */

#include "test.h"

	TEST_BEGIN

	/* minstret counts retired instructions; a read sees those before it. */
	TEST_CASE(1, a2, 3, csrr a0, minstret; nop; nop; csrr a1, minstret; \
		  sub a2, a1, a0)
	TEST_CASE(2, a2, 1, csrr a0, minstret; csrr a1, instret; sub a2, a1, a0)

	/* A write takes effect for the next instruction, with no increment
	   for the writer; the carry reaches minstreth. */
	TEST_CASE(3, a2, 0xffffffff, csrw minstreth, zero; li a0, -1; \
		  csrw minstret, a0; csrr a2, minstret)
	TEST_CASE(4, a2, 1, csrr a2, minstreth)
	TEST_CASE(5, a2, 1, csrr a2, instreth)
	TEST_CASE(6, a2, 0x00000001, csrw minstret, zero; nop; csrr a2, minstret)

	/* mcycle moves on, and its alias agrees with it. Exact values
	   depend on the implementation, so only the order is checked. */
	TEST_CASE(7, a2, 1, csrr a0, mcycle; nop; csrr a1, mcycle; \
		  sltu a2, a0, a1)
	TEST_CASE(8, a2, 1, li a0, 0x10000; csrw mcycle, a0; csrr a1, cycle; \
		  sltu a2, a1, a0; xori a2, a2, 1)
	TEST_CASE(9, a2, 0, csrw mcycleh, zero; csrr a2, cycleh)

	/* mcountinhibit stops both counters, including for the
	   instruction that sets it. */
	TEST_CASE(10, a2, 0x00000005, csrwi mcountinhibit, 5; \
		  csrr a2, mcountinhibit)
	TEST_CASE(11, a2, 0, csrr a0, minstret; nop; nop; csrr a1, minstret; \
		  sub a2, a1, a0)
	TEST_CASE(12, a2, 0, csrr a0, mcycle; nop; nop; csrr a1, mcycle; \
		  sub a2, a1, a0)
	TEST_CASE(13, a2, 0, li a0, -1; csrw mcountinhibit, a0; \
		  csrr a1, mcountinhibit; addi a2, a1, -5)
	TEST_CASE(14, a2, 2, csrr a0, minstret; csrwi mcountinhibit, 0; \
		  csrr a1, minstret; nop; csrr a3, minstret; \
		  sub a2, a1, a0; sub a3, a3, a1; add a2, a2, a3)

	/* time reads without trapping. */
	TEST_CASE(15, zero, 0, csrr a2, time; csrr a2, timeh)

	TEST_END
