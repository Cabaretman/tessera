/*
 * Taking interrupts: each line, the mie and mstatus.MIE gates, the
 * order when several are due, and mstatus inside the handler.
 *
 * The exact instruction an interrupt arrives at is not checked: the
 * core may take one a few instructions later than tsim.
 */

#include "test.h"

/* Raise lines, wait a while with interrupts enabled, then disable. */
#define RAISE_AND_WAIT(lines)		\
	li	a0, SYSCON_IRQ;		\
	li	a1, lines;		\
	sw	a1, 0(a0);		\
	csrsi	mstatus, 8;		\
	NOPS_3; NOPS_3; NOPS_3; NOPS_3;	\
	csrci	mstatus, 8

	TEST_BEGIN
	la	t5, handler
	csrw	mtvec, t5
	li	a1, 0x888
	csrw	mie, a1

	TEST_TRAP_BEGIN(1)
	RAISE_AND_WAIT(IRQ_MSI)
	TEST_EXPECT(s5, 1)
	TEST_EXPECT(s2, 0x80000003)

	TEST_TRAP_BEGIN(2)
	RAISE_AND_WAIT(IRQ_MTI)
	TEST_EXPECT(s5, 1)
	TEST_EXPECT(s2, 0x80000007)

	TEST_TRAP_BEGIN(3)
	RAISE_AND_WAIT(IRQ_MEI)
	TEST_EXPECT(s5, 1)
	TEST_EXPECT(s2, 0x8000000b)

	/* Inside the handler MIE is clear and MPIE set. */
	TEST_EXPECT(s4, 0x1880)

	/* All three at once: MEI, then MSI, then MTI. */
	TEST_TRAP_BEGIN(4)
	li	s7, 0
	RAISE_AND_WAIT(IRQ_MSI | IRQ_MTI | IRQ_MEI)
	TEST_EXPECT(s5, 3)
	TEST_EXPECT(s7, 0x0b37)

	/* With MIE clear nothing is taken; setting it takes the pending
	   one straight away. */
	TEST_TRAP_BEGIN(5)
	li	a0, SYSCON_IRQ
	li	a1, IRQ_MTI
	sw	a1, 0(a0)
	NOPS_3
	NOPS_3
	TEST_NO_TRAP
	csrsi	mstatus, 8
	NOPS_3
	NOPS_3
	csrci	mstatus, 8
	TEST_EXPECT(s5, 1)

	/* Disabled in mie: not taken, even with MIE set. */
	TEST_TRAP_BEGIN(6)
	li	a1, 0x808
	csrw	mie, a1
	li	a0, SYSCON_IRQ
	li	a1, IRQ_MTI
	sw	a1, 0(a0)
	csrsi	mstatus, 8
	NOPS_3
	NOPS_3
	csrci	mstatus, 8
	TEST_NO_TRAP
	li	a1, 0x888		/* now enable it */
	csrw	mie, a1
	csrsi	mstatus, 8
	NOPS_3
	NOPS_3
	csrci	mstatus, 8
	TEST_EXPECT(s5, 1)
	TEST_EXPECT(s2, 0x80000007)

	/* The interrupted instruction runs after the handler: a loop that
	   sums 1..20 gets the right answer with an interrupt inside it. */
	TEST_TRAP_BEGIN(7)
	li	a2, 0
	li	a3, 20
	li	a0, SYSCON_IRQ
	li	a1, IRQ_MEI
	sw	a1, 0(a0)
	csrsi	mstatus, 8
1:	add	a2, a2, a3
	addi	a3, a3, -1
	bnez	a3, 1b
	csrci	mstatus, 8
	TEST_EXPECT(s5, 1)
	TEST_EXPECT(a2, 210)

	/* Interrupts with loads, stores, multiplies and divides around. */
	TEST_TRAP_BEGIN(8)
	la	a4, buf
	li	a3, 7
	li	a0, SYSCON_IRQ
	li	a1, IRQ_MSI
	sw	a1, 0(a0)
	csrsi	mstatus, 8
	sw	a3, 0(a4)
	lw	a2, 0(a4)
	mul	a2, a2, a3
	div	a2, a2, a3
	sw	a2, 4(a4)
	lw	a2, 4(a4)
	addi	a2, a2, 1
	csrci	mstatus, 8
	TEST_EXPECT(s5, 1)
	TEST_EXPECT(a2, 8)

	TEST_END

/*
 * Log the cause in s7, lower the line it came from, count in s5. Uses
 * t4, t5 and s6.
 */
	.balign	4
handler:
	csrr	s2, mcause
	csrr	s4, mstatus
	andi	t5, s2, 0xf
	slli	s7, s7, 4
	or	s7, s7, t5
	li	t4, 1
	sll	t4, t4, t5
	not	t4, t4
	li	t5, SYSCON_IRQ
	lw	s6, 0(t5)
	and	s6, s6, t4
	sw	s6, 0(t5)
	addi	s5, s5, 1
	mret

	.data
	.balign	8
buf:	.word	0, 0
