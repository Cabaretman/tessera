/*
 * Nothing younger than a trapping instruction, or than MRET, may take
 * effect. Each case puts a victim instruction 0-3 instructions behind
 * one, which on the core means in MEM, EX, ID or IF when the trap is
 * taken in WB, and checks that the victim did nothing.
 *
 * The handler, skip_n, resumes s6 bytes past mepc, so it skips the gap
 * and the victim. For MRET, mepc points past the victim instead.
 */

#include "test.h"

/* Trapping instructions, with any set-up. a4 points at vdat. */
#define SETUP_ecall(n)
#define SETUP_ebreak(n)
#define SETUP_illegal(n)
#define SETUP_lwmis(n)
#define SETUP_swmis(n)
#define SETUP_csrill(n)
#define SETUP_jalrmis(n)	la a5, skipped_ ## n
#define SETUP_mret(n)		la t5, resume_ ## n; csrw mepc, t5

#define TRAP_ecall(n)		ecall
#define TRAP_ebreak(n)		ebreak
#define TRAP_illegal(n)		.word 0
#define TRAP_lwmis(n)		lw a5, 1(a4)
#define TRAP_swmis(n)		sw a1, 2(a4)
#define TRAP_csrill(n)		csrr a5, 0x7c0
#define TRAP_jalrmis(n)		jalr ra, 2(a5)
#define TRAP_mret(n)		mret

#define TRAPS_ecall		1
#define TRAPS_ebreak		1
#define TRAPS_illegal		1
#define TRAPS_lwmis		1
#define TRAPS_swmis		1
#define TRAPS_csrill		1
#define TRAPS_jalrmis		1
#define TRAPS_mret		0

/* Victims and the check that each had no effect. */
#define VICTIM_store(n)		sw a1, 0(a0)
#define VICTIM_csr(n)		csrw mscratch, a1
#define VICTIM_alu(n)		addi a2, a2, 1
#define VICTIM_div(n)		div a2, a1, a3
#define VICTIM_load(n)		lw a2, 4(a0)
#define VICTIM_jal(n)		jal ra, test_fail
#define VICTIM_branch(n)	beq zero, zero, bad_ ## n

#define CHECK_store(n)		lw a2, 0(a0); TEST_EXPECT(a2, 0x11111111)
#define CHECK_csr(n)		csrr a2, mscratch; TEST_EXPECT(a2, 0x33)
#define CHECK_alu(n)		TEST_EXPECT(a2, 0x5a)
#define CHECK_div(n)		TEST_EXPECT(a2, 0x5a)
#define CHECK_load(n)		TEST_EXPECT(a2, 0x5a)
#define CHECK_jal(n)		TEST_EXPECT(ra, 0x5a)
#define CHECK_branch(n)		j ok_ ## n; bad_ ## n: j test_fail; ok_ ## n:

#define PIPE(n, k, v, gap)			\
test_ ## n:					\
	li	TESTNUM, n;			\
	li	s5, 0;				\
	li	s6, 4 * (gap + 2);		\
	la	a0, vdat;			\
	mv	a4, a0;				\
	li	a1, 0x11111111;			\
	sw	a1, 0(a0);			\
	li	a1, 0x33;			\
	csrw	mscratch, a1;			\
	li	a1, 0x22222222;			\
	li	a2, 0x5a;			\
	li	a3, 7;				\
	li	ra, 0x5a;			\
	SETUP_ ## k(n);				\
	TRAP_ ## k(n);				\
	NOPS(gap);				\
	VICTIM_ ## v(n);			\
resume_ ## n:					\
	TEST_EXPECT(s5, TRAPS_ ## k);		\
	CHECK_ ## v(n);				\
	j	1f;				\
skipped_ ## n:					\
	j	test_fail;			\
	j	test_fail;			\
1:

	TEST_BEGIN
	la	t5, skip_n
	csrw	mtvec, t5

	PIPE(1, ecall, store, 0)
	PIPE(2, ecall, store, 1)
	PIPE(3, ecall, store, 2)
	PIPE(4, ecall, store, 3)
	PIPE(5, ecall, csr, 0)
	PIPE(6, ecall, csr, 1)
	PIPE(7, ecall, csr, 2)
	PIPE(8, ecall, csr, 3)
	PIPE(9, ecall, alu, 0)
	PIPE(10, ecall, alu, 1)
	PIPE(11, ecall, alu, 2)
	PIPE(12, ecall, alu, 3)
	PIPE(13, ecall, div, 0)
	PIPE(14, ecall, div, 1)
	PIPE(15, ecall, div, 2)
	PIPE(16, ecall, div, 3)
	PIPE(17, ecall, load, 0)
	PIPE(18, ecall, load, 1)
	PIPE(19, ecall, load, 2)
	PIPE(20, ecall, load, 3)
	PIPE(21, ecall, jal, 0)
	PIPE(22, ecall, jal, 1)
	PIPE(23, ecall, jal, 2)
	PIPE(24, ecall, jal, 3)
	PIPE(25, ecall, branch, 0)
	PIPE(26, ecall, branch, 1)
	PIPE(27, ecall, branch, 2)
	PIPE(28, ecall, branch, 3)

	PIPE(29, ebreak, store, 0)
	PIPE(30, ebreak, store, 1)
	PIPE(31, ebreak, store, 2)
	PIPE(32, ebreak, store, 3)
	PIPE(33, ebreak, csr, 0)
	PIPE(34, ebreak, csr, 1)
	PIPE(35, ebreak, csr, 2)
	PIPE(36, ebreak, csr, 3)
	PIPE(37, ebreak, alu, 0)
	PIPE(38, ebreak, alu, 1)
	PIPE(39, ebreak, alu, 2)
	PIPE(40, ebreak, alu, 3)
	PIPE(41, ebreak, div, 0)
	PIPE(42, ebreak, div, 1)
	PIPE(43, ebreak, div, 2)
	PIPE(44, ebreak, div, 3)
	PIPE(45, ebreak, load, 0)
	PIPE(46, ebreak, load, 1)
	PIPE(47, ebreak, load, 2)
	PIPE(48, ebreak, load, 3)
	PIPE(49, ebreak, jal, 0)
	PIPE(50, ebreak, jal, 1)
	PIPE(51, ebreak, jal, 2)
	PIPE(52, ebreak, jal, 3)
	PIPE(53, ebreak, branch, 0)
	PIPE(54, ebreak, branch, 1)
	PIPE(55, ebreak, branch, 2)
	PIPE(56, ebreak, branch, 3)

	PIPE(57, illegal, store, 0)
	PIPE(58, illegal, store, 1)
	PIPE(59, illegal, store, 2)
	PIPE(60, illegal, store, 3)
	PIPE(61, illegal, csr, 0)
	PIPE(62, illegal, csr, 1)
	PIPE(63, illegal, csr, 2)
	PIPE(64, illegal, csr, 3)
	PIPE(65, illegal, alu, 0)
	PIPE(66, illegal, alu, 1)
	PIPE(67, illegal, alu, 2)
	PIPE(68, illegal, alu, 3)
	PIPE(69, illegal, div, 0)
	PIPE(70, illegal, div, 1)
	PIPE(71, illegal, div, 2)
	PIPE(72, illegal, div, 3)
	PIPE(73, illegal, load, 0)
	PIPE(74, illegal, load, 1)
	PIPE(75, illegal, load, 2)
	PIPE(76, illegal, load, 3)
	PIPE(77, illegal, jal, 0)
	PIPE(78, illegal, jal, 1)
	PIPE(79, illegal, jal, 2)
	PIPE(80, illegal, jal, 3)
	PIPE(81, illegal, branch, 0)
	PIPE(82, illegal, branch, 1)
	PIPE(83, illegal, branch, 2)
	PIPE(84, illegal, branch, 3)

	PIPE(85, lwmis, store, 0)
	PIPE(86, lwmis, store, 1)
	PIPE(87, lwmis, store, 2)
	PIPE(88, lwmis, store, 3)
	PIPE(89, lwmis, csr, 0)
	PIPE(90, lwmis, csr, 1)
	PIPE(91, lwmis, csr, 2)
	PIPE(92, lwmis, csr, 3)
	PIPE(93, lwmis, alu, 0)
	PIPE(94, lwmis, alu, 1)
	PIPE(95, lwmis, alu, 2)
	PIPE(96, lwmis, alu, 3)
	PIPE(97, lwmis, div, 0)
	PIPE(98, lwmis, div, 1)
	PIPE(99, lwmis, div, 2)
	PIPE(100, lwmis, div, 3)
	PIPE(101, lwmis, load, 0)
	PIPE(102, lwmis, load, 1)
	PIPE(103, lwmis, load, 2)
	PIPE(104, lwmis, load, 3)
	PIPE(105, lwmis, jal, 0)
	PIPE(106, lwmis, jal, 1)
	PIPE(107, lwmis, jal, 2)
	PIPE(108, lwmis, jal, 3)
	PIPE(109, lwmis, branch, 0)
	PIPE(110, lwmis, branch, 1)
	PIPE(111, lwmis, branch, 2)
	PIPE(112, lwmis, branch, 3)

	PIPE(113, swmis, store, 0)
	PIPE(114, swmis, store, 1)
	PIPE(115, swmis, store, 2)
	PIPE(116, swmis, store, 3)
	PIPE(117, swmis, csr, 0)
	PIPE(118, swmis, csr, 1)
	PIPE(119, swmis, csr, 2)
	PIPE(120, swmis, csr, 3)
	PIPE(121, swmis, alu, 0)
	PIPE(122, swmis, alu, 1)
	PIPE(123, swmis, alu, 2)
	PIPE(124, swmis, alu, 3)
	PIPE(125, swmis, div, 0)
	PIPE(126, swmis, div, 1)
	PIPE(127, swmis, div, 2)
	PIPE(128, swmis, div, 3)
	PIPE(129, swmis, load, 0)
	PIPE(130, swmis, load, 1)
	PIPE(131, swmis, load, 2)
	PIPE(132, swmis, load, 3)
	PIPE(133, swmis, jal, 0)
	PIPE(134, swmis, jal, 1)
	PIPE(135, swmis, jal, 2)
	PIPE(136, swmis, jal, 3)
	PIPE(137, swmis, branch, 0)
	PIPE(138, swmis, branch, 1)
	PIPE(139, swmis, branch, 2)
	PIPE(140, swmis, branch, 3)

	PIPE(141, csrill, store, 0)
	PIPE(142, csrill, store, 1)
	PIPE(143, csrill, store, 2)
	PIPE(144, csrill, store, 3)
	PIPE(145, csrill, csr, 0)
	PIPE(146, csrill, csr, 1)
	PIPE(147, csrill, csr, 2)
	PIPE(148, csrill, csr, 3)
	PIPE(149, csrill, alu, 0)
	PIPE(150, csrill, alu, 1)
	PIPE(151, csrill, alu, 2)
	PIPE(152, csrill, alu, 3)
	PIPE(153, csrill, div, 0)
	PIPE(154, csrill, div, 1)
	PIPE(155, csrill, div, 2)
	PIPE(156, csrill, div, 3)
	PIPE(157, csrill, load, 0)
	PIPE(158, csrill, load, 1)
	PIPE(159, csrill, load, 2)
	PIPE(160, csrill, load, 3)
	PIPE(161, csrill, jal, 0)
	PIPE(162, csrill, jal, 1)
	PIPE(163, csrill, jal, 2)
	PIPE(164, csrill, jal, 3)
	PIPE(165, csrill, branch, 0)
	PIPE(166, csrill, branch, 1)
	PIPE(167, csrill, branch, 2)
	PIPE(168, csrill, branch, 3)

	PIPE(169, jalrmis, store, 0)
	PIPE(170, jalrmis, store, 1)
	PIPE(171, jalrmis, store, 2)
	PIPE(172, jalrmis, store, 3)
	PIPE(173, jalrmis, csr, 0)
	PIPE(174, jalrmis, csr, 1)
	PIPE(175, jalrmis, csr, 2)
	PIPE(176, jalrmis, csr, 3)
	PIPE(177, jalrmis, alu, 0)
	PIPE(178, jalrmis, alu, 1)
	PIPE(179, jalrmis, alu, 2)
	PIPE(180, jalrmis, alu, 3)
	PIPE(181, jalrmis, div, 0)
	PIPE(182, jalrmis, div, 1)
	PIPE(183, jalrmis, div, 2)
	PIPE(184, jalrmis, div, 3)
	PIPE(185, jalrmis, load, 0)
	PIPE(186, jalrmis, load, 1)
	PIPE(187, jalrmis, load, 2)
	PIPE(188, jalrmis, load, 3)
	PIPE(189, jalrmis, jal, 0)
	PIPE(190, jalrmis, jal, 1)
	PIPE(191, jalrmis, jal, 2)
	PIPE(192, jalrmis, jal, 3)
	PIPE(193, jalrmis, branch, 0)
	PIPE(194, jalrmis, branch, 1)
	PIPE(195, jalrmis, branch, 2)
	PIPE(196, jalrmis, branch, 3)

	PIPE(197, mret, store, 0)
	PIPE(198, mret, store, 1)
	PIPE(199, mret, store, 2)
	PIPE(200, mret, store, 3)
	PIPE(201, mret, csr, 0)
	PIPE(202, mret, csr, 1)
	PIPE(203, mret, csr, 2)
	PIPE(204, mret, csr, 3)
	PIPE(205, mret, alu, 0)
	PIPE(206, mret, alu, 1)
	PIPE(207, mret, alu, 2)
	PIPE(208, mret, alu, 3)
	PIPE(209, mret, div, 0)
	PIPE(210, mret, div, 1)
	PIPE(211, mret, div, 2)
	PIPE(212, mret, div, 3)
	PIPE(213, mret, load, 0)
	PIPE(214, mret, load, 1)
	PIPE(215, mret, load, 2)
	PIPE(216, mret, load, 3)
	PIPE(217, mret, jal, 0)
	PIPE(218, mret, jal, 1)
	PIPE(219, mret, jal, 2)
	PIPE(220, mret, jal, 3)
	PIPE(221, mret, branch, 0)
	PIPE(222, mret, branch, 1)
	PIPE(223, mret, branch, 2)
	PIPE(224, mret, branch, 3)

	/* A divide killed in EX must leave the divider free: the next
	   divide, soon after, gets its own result. */
test_225:
	li	TESTNUM, 225
	li	s6, 8
	li	a1, 0x22222222
	li	a3, 7
	li	a4, 1000
	ecall
	div	a2, a1, a3
	div	a5, a4, a3
	TEST_EXPECT(a5, 142)

	TEST_END

	.balign	4
skip_n:
	csrr	s2, mcause
	csrr	s3, mepc
	addi	s5, s5, 1
	add	t5, s3, s6
	csrw	mepc, t5
	mret

	.data
	.balign	8
vdat:	.word	0x11111111, 0x44444444
