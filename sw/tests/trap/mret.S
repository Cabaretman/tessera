/* MRET, mstatus stacking on trap entry, and the trap CSRs as seen by
   the instruction right after a write */

#include "test.h"

	TEST_BEGIN
	TRAP_SETUP

	/* Trap with MIE set: MIE clear and MPIE set inside the handler,
	   MIE back on after MRET. */
	TEST_TRAP_BEGIN(1)
	la	t5, peek
	csrw	mtvec, t5
	csrsi	mstatus, 8
TRAP_AT(1)
	ecall
	TEST_TRAP_END(1, CAUSE_ECALL_M, TVAL_ZERO(1))
	TEST_EXPECT(s6, 0x1880)
	csrr	a2, mstatus
	TEST_EXPECT(a2, 0x1888)

	/* Trap with MIE clear: MPIE clear inside, MPIE set after MRET. */
	TEST_TRAP_BEGIN(2)
	csrci	mstatus, 8
TRAP_AT(2)
	ecall
	TEST_TRAP_END(2, CAUSE_ECALL_M, TVAL_ZERO(2))
	TEST_EXPECT(s6, 0x1800)
	csrr	a2, mstatus
	TEST_EXPECT(a2, 0x1880)

	/* MRET without a trap: to mepc, MIE from MPIE. */
	TEST_CASE(3, a2, 0x1888, li a0, 0x80; csrw mstatus, a0; \
		  la a0, 1f; csrw mepc, a0; mret; j test_fail; \
		  1: csrr a2, mstatus)
	TEST_CASE(4, a2, 0x1880, csrw mstatus, zero; \
		  la a0, 1f; csrw mepc, a0; mret; j test_fail; \
		  1: csrr a2, mstatus)

	/* mepc written by the instruction right before MRET, twice. */
	TEST_CASE(5, a2, 7, la a0, 1f; la a1, 2f; csrw mepc, a0; \
		  csrw mepc, a1; mret; j test_fail; 1: j test_fail; \
		  2: li a2, 7)

	/* mtvec written right before the trapping instruction. */
	TEST_TRAP_BEGIN(6)
	li	s6, 0
	csrci	mstatus, 8
	la	t5, trap_skip
	csrw	mtvec, t5
	la	t5, peek
	csrw	mtvec, t5
	ebreak
	TEST_EXPECT(s5, 1)
	TEST_EXPECT(s6, 0x1800)

	/* Vectored mode moves interrupts only: exceptions use the base. */
	TEST_TRAP_BEGIN(7)
	la	t5, trap_skip
	ori	t5, t5, 1
	csrw	mtvec, t5
TRAP_AT(7)
	ecall
	TEST_TRAP_END(7, CAUSE_ECALL_M, TVAL_ZERO(7))

	/* MRET retires and is counted. */
	TEST_TRAP_BEGIN(8)
	la	a0, 1f
	csrw	mepc, a0
	csrr	a0, minstret
	mret
1:	csrr	a1, minstret
	sub	a2, a1, a0
	TEST_EXPECT(a2, 2)

	/* WFI completes, without a trap, once an interrupt enabled in mie
	   is pending, even with mstatus.MIE clear. */
	TEST_TRAP_BEGIN(9)
	csrci	mstatus, 8
	li	a0, 8
	csrw	mie, a0
	li	a1, SYSCON_IRQ
	sw	a0, 0(a1)
	li	a2, 1
	wfi
	addi	a2, a2, 1
	sw	zero, 0(a1)
	csrw	mie, zero
	TEST_NO_TRAP
	TEST_EXPECT(a2, 2)

	TEST_END

/* Handler that also records mstatus in s6. */
	.balign	4
peek:
	csrr	s6, mstatus
	j	trap_skip
