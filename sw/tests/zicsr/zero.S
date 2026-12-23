/* CSRs that read zero: identification registers and unimplemented counters */

#include "test.h"

	TEST_BEGIN

	TEST_CASE(1, a2, 0, csrr a2, mvendorid)
	TEST_CASE(2, a2, 0, csrr a2, marchid)
	TEST_CASE(3, a2, 0, csrr a2, mimpid)
	TEST_CASE(4, a2, 0, csrr a2, mhartid)
	TEST_CASE(5, a2, 0, csrr a2, 0xf15)	/* mconfigptr */

	/* Performance counters 3-31 and their events: present, read zero,
	   writes ignored. */
	TEST_CASE(6, a2, 0, li a0, -1; csrw mhpmcounter3, a0; \
		  csrr a2, mhpmcounter3)
	TEST_CASE(7, a2, 0, li a0, -1; csrw mhpmcounter31h, a0; \
		  csrr a2, mhpmcounter31h)
	TEST_CASE(8, a2, 0, li a0, -1; csrw mhpmevent3, a0; csrr a2, mhpmevent3)
	TEST_CASE(9, a2, 0, li a0, -1; csrw mhpmevent31, a0; \
		  csrr a2, mhpmevent31)
	TEST_CASE(10, a2, 0, csrr a2, hpmcounter3)
	TEST_CASE(11, a2, 0, csrr a2, hpmcounter31h)

	TEST_END
