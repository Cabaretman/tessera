/* Interrupt lines from the system controller, as seen in mip */

#include "test.h"

#define READ_MIP_AFTER(val)	\
	li a0, SYSCON_IRQ;	\
	li a1, val;		\
	sw a1, 0(a0);		\
	csrr a2, mip

	TEST_BEGIN

	/* Nothing is enabled, so none of this interrupts. */
	TEST_CASE(1, a2, 0x000, READ_MIP_AFTER(0))
	TEST_CASE(2, a2, 0x008, READ_MIP_AFTER(IRQ_MSI))
	TEST_CASE(3, a2, 0x080, READ_MIP_AFTER(IRQ_MTI))
	TEST_CASE(4, a2, 0x800, READ_MIP_AFTER(IRQ_MEI))
	TEST_CASE(5, a2, 0x888, READ_MIP_AFTER(0xffffffff))
	TEST_CASE(6, a2, 0x000, READ_MIP_AFTER(0x777))

	/* The register reads back masked to the three lines. */
	TEST_CASE(7, a2, 0x808, li a0, SYSCON_IRQ; li a1, 0xfffff80f; \
		  sw a1, 0(a0); lw a2, 0(a0))

	/* The lines stay as written. */
	TEST_CASE(8, a2, 0x808, csrr a2, mip)

	/* Enabled in mie with MIE clear: pending, not taken. */
	TEST_CASE(9, a2, 0x808, li a1, 0x888; csrw mie, a1; nop; nop; \
		  csrr a2, mip)

	TEST_CASE(10, a2, 0, li a0, SYSCON_IRQ; sw zero, 0(a0); csrw mie, zero; \
		  csrr a2, mip)

	TEST_END
