/*
 * WFI completes once an interrupt enabled in mie is pending, whether
 * or not mstatus.MIE lets it be taken. Each case raises the line
 * before the WFI with MIE clear, the usual idle loop, so that the
 * interrupt cannot arrive before the WFI and leave it waiting forever.
 */

#include "test.h"

	TEST_BEGIN
	la	t5, handler
	csrw	mtvec, t5

	/* Pending and enabled, MIE clear: WFI falls through, no trap. */
	TEST_TRAP_BEGIN(1)
	li	a1, IRQ_MTI
	csrw	mie, a1
	li	a0, SYSCON_IRQ
	sw	a1, 0(a0)
	li	a2, 1
	wfi
	addi	a2, a2, 1
	TEST_NO_TRAP
	TEST_EXPECT(a2, 2)

	/* Then setting MIE takes it. */
	csrsi	mstatus, 8
	NOPS_3
	NOPS_3
	csrci	mstatus, 8
	TEST_EXPECT(s5, 1)
	TEST_EXPECT(s2, 0x80000007)

	/* Any one of several enabled lines wakes it. */
	TEST_TRAP_BEGIN(2)
	li	a1, IRQ_MSI | IRQ_MEI
	csrw	mie, a1
	li	a0, SYSCON_IRQ
	li	a1, IRQ_MEI
	sw	a1, 0(a0)
	wfi
	wfi
	csrsi	mstatus, 8
	NOPS_3
	NOPS_3
	csrci	mstatus, 8
	TEST_EXPECT(s5, 1)
	TEST_EXPECT(s2, 0x8000000b)

	/* WFI right after the store that raises the line, and right after
	   the write to mie that enables it. */
	TEST_TRAP_BEGIN(3)
	csrw	mie, zero
	li	a0, SYSCON_IRQ
	li	a1, IRQ_MSI
	sw	a1, 0(a0)
	csrw	mie, a1
	wfi
	sw	zero, 0(a0)
	li	a1, IRQ_MEI
	csrw	mie, a1
	sw	a1, 0(a0)
	wfi
	sw	zero, 0(a0)
	TEST_NO_TRAP

	/* WFI with MIE set and an interrupt due. The core takes it after
	   the WFI, with mepc pointing past it; tsim on its own takes it
	   before. This handler clears MPIE, so the WFI that follows the
	   return completes either way. The NOP keeps the store, which the
	   core does not interrupt, away from the WFI. */
	TEST_TRAP_BEGIN(4)
	la	t5, handler_mpie
	csrw	mtvec, t5
	li	a1, IRQ_MTI
	csrw	mie, a1
	li	a0, SYSCON_IRQ
	sw	a1, 0(a0)
	csrsi	mstatus, 8
wfi_4:	wfi
	nop
	sw	zero, 0(a0)
	TEST_EXPECT(s5, 1)
	la	t6, wfi_4
	beq	s3, t6, 1f
	addi	t6, t6, 4
	beq	s3, t6, 1f
	j	test_fail
1:

	TEST_END

	.balign	4
handler_mpie:
	csrr	s3, mepc
	li	t5, 0x80
	csrc	mstatus, t5
	addi	s5, s5, 1
	mret

	.balign	4
handler:
	csrr	s2, mcause
	li	t5, SYSCON_IRQ
	sw	zero, 0(t5)
	addi	s5, s5, 1
	mret
