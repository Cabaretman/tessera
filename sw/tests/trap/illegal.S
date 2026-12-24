/* Illegal instruction: mcause 2, mtval the instruction, rd untouched */

#include "test.h"

	TEST_BEGIN
	TRAP_SETUP

	/* Words that are not instructions at all. */
	TEST_TRAP_BEGIN(1)
TRAP_AT(1)
	.word	0x00000000
	TEST_TRAP_END(1, CAUSE_ILLEGAL, TVAL_INSN(1))

	TEST_TRAP_BEGIN(2)
TRAP_AT(2)
	.word	0xffffffff
	TEST_TRAP_END(2, CAUSE_ILLEGAL, TVAL_INSN(2))

	/* A compressed encoding; there is no C extension. */
	TEST_TRAP_BEGIN(3)
TRAP_AT(3)
	.word	0x00004501
	TEST_TRAP_END(3, CAUSE_ILLEGAL, TVAL_INSN(3))

	/* custom-2 opcode */
	TEST_TRAP_BEGIN(4)
TRAP_AT(4)
	.word	0x0000005b
	TEST_TRAP_END(4, CAUSE_ILLEGAL, TVAL_INSN(4))

	/* Reserved funct fields: sll with funct7 0x20, ld, fence funct3 2,
	   a branch with funct3 2, jalr with funct3 1. */
	TEST_TRAP_BEGIN(5)
	li	a2, 0x5a
TRAP_AT(5)
	.word	0x40001633		/* "sll" a2, x0, x0, funct7 0x20 */
	TEST_TRAP_END(5, CAUSE_ILLEGAL, TVAL_INSN(5))
	TEST_EXPECT(a2, 0x5a)

	TEST_TRAP_BEGIN(6)
	li	a2, 0x5a
	la	a0, tdat
TRAP_AT(6)
	.word	0x00053603		/* "ld" a2, 0(a0) */
	TEST_TRAP_END(6, CAUSE_ILLEGAL, TVAL_INSN(6))
	TEST_EXPECT(a2, 0x5a)

	TEST_TRAP_BEGIN(7)
TRAP_AT(7)
	.word	0x0000200f
	TEST_TRAP_END(7, CAUSE_ILLEGAL, TVAL_INSN(7))

	TEST_TRAP_BEGIN(8)
TRAP_AT(8)
	.word	0x00002063		/* funct3 2 branch to itself */
	TEST_TRAP_END(8, CAUSE_ILLEGAL, TVAL_INSN(8))

	TEST_TRAP_BEGIN(9)
	li	a2, 0x5a
TRAP_AT(9)
	.word	0x00001667		/* jalr a2, 0(x0), funct3 1 */
	TEST_TRAP_END(9, CAUSE_ILLEGAL, TVAL_INSN(9))
	TEST_EXPECT(a2, 0x5a)

	/* System encodings that do not exist in M-mode only: SRET, URET,
	   MRET with rd set, an unknown funct12. */
	TEST_TRAP_BEGIN(10)
TRAP_AT(10)
	.word	0x10200073
	TEST_TRAP_END(10, CAUSE_ILLEGAL, TVAL_INSN(10))

	TEST_TRAP_BEGIN(11)
TRAP_AT(11)
	.word	0x00200073
	TEST_TRAP_END(11, CAUSE_ILLEGAL, TVAL_INSN(11))

	TEST_TRAP_BEGIN(12)
TRAP_AT(12)
	.word	0x302000f3
	TEST_TRAP_END(12, CAUSE_ILLEGAL, TVAL_INSN(12))

	TEST_TRAP_BEGIN(13)
TRAP_AT(13)
	.word	0x7ff00073
	TEST_TRAP_END(13, CAUSE_ILLEGAL, TVAL_INSN(13))

	/* CSR accesses: an absent CSR, a write to a read-only one. rd keeps
	   its value and the CSR is not written. */
	TEST_TRAP_BEGIN(14)
	li	a2, 0x5a
TRAP_AT(14)
	csrr	a2, 0x7c0
	TEST_TRAP_END(14, CAUSE_ILLEGAL, TVAL_INSN(14))
	TEST_EXPECT(a2, 0x5a)

	TEST_TRAP_BEGIN(15)
	li	a2, 0x5a
	li	a0, 7
TRAP_AT(15)
	csrrw	a2, mhartid, a0
	TEST_TRAP_END(15, CAUSE_ILLEGAL, TVAL_INSN(15))
	TEST_EXPECT(a2, 0x5a)

	TEST_TRAP_BEGIN(16)
	li	a0, 1
TRAP_AT(16)
	csrrs	zero, cycle, a0
	TEST_TRAP_END(16, CAUSE_ILLEGAL, TVAL_INSN(16))

	TEST_TRAP_BEGIN(17)
TRAP_AT(17)
	csrrwi	zero, time, 0
	TEST_TRAP_END(17, CAUSE_ILLEGAL, TVAL_INSN(17))

	/* A read-only CSR read with no write is legal. */
	TEST_TRAP_BEGIN(18)
	csrrs	a2, mhartid, zero
	csrrci	a2, instret, 0
	TEST_NO_TRAP

	/* An illegal write to mscratch's neighbour leaves mscratch alone. */
	TEST_TRAP_BEGIN(19)
	li	a0, 0x1234
	csrw	mscratch, a0
	li	a1, -1
TRAP_AT(19)
	csrw	0x34a, a1
	TEST_TRAP_END(19, CAUSE_ILLEGAL, TVAL_INSN(19))
	csrr	a2, mscratch
	TEST_EXPECT(a2, 0x1234)

	/* Two in a row: both trap, the second's pc is recorded last. */
	TEST_TRAP_BEGIN(20)
	.word	0x00000000
TRAP_AT(20)
	.word	0x00000000
	TEST_EXPECT(s5, 2)
	la	t5, trap_20
	beq	s3, t5, 1f
	j	test_fail
1:

	TEST_END

	.data
	.balign	8
tdat:	.word	0x11111111, 0x22222222
