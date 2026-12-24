/*
 * Start-up and result reporting for bare-metal tests.
 *
 * Every integer register is cleared before the test runs. tsim starts
 * with zeroed registers, but the RTL register file has no reset, so a
 * test must not depend on the initial value of any register.
 *
 * test_pass and test_fail end the run through the system controller
 * EXIT register: 0 for pass, the current test number (held in gp) for
 * a failure. Test numbers start at 1, so a failure is never reported
 * as a pass.
 *
 * mtvec is left at zero, so a stray trap ends the run in the
 * simulators with the cause printed. Tests that expect traps point
 * mtvec at trap_skip (TRAP_SETUP in test.h), which records the trap in
 * s2-s5 and resumes after the trapping instruction:
 *
 *   s2  mcause      s3  mepc      s4  mtval      s5  traps taken
 *
 * It uses t5 and nothing else.
 */

#define SYSCON_EXIT 0x10004000

	.section .text.init, "ax", @progbits
	.globl	_start
_start:
	li	x1, 0
	li	x2, 0
	li	x3, 0
	li	x4, 0
	li	x5, 0
	li	x6, 0
	li	x7, 0
	li	x8, 0
	li	x9, 0
	li	x10, 0
	li	x11, 0
	li	x12, 0
	li	x13, 0
	li	x14, 0
	li	x15, 0
	li	x16, 0
	li	x17, 0
	li	x18, 0
	li	x19, 0
	li	x20, 0
	li	x21, 0
	li	x22, 0
	li	x23, 0
	li	x24, 0
	li	x25, 0
	li	x26, 0
	li	x27, 0
	li	x28, 0
	li	x29, 0
	li	x30, 0
	li	x31, 0
	la	sp, __stack_top
	j	test_entry

	.text
	.globl	test_pass
test_pass:
	li	t0, SYSCON_EXIT
	sw	zero, 0(t0)
1:	j	1b

	.globl	test_fail
test_fail:
	li	t0, SYSCON_EXIT
	sw	gp, 0(t0)
1:	j	1b

	.balign	4
	.globl	trap_skip
trap_skip:
	csrr	s2, mcause
	csrr	s3, mepc
	csrr	s4, mtval
	addi	s5, s5, 1
	addi	t5, s3, 4
	csrw	mepc, t5
	mret
