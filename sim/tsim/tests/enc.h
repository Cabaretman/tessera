/*
 * RV32I encoders for tsim tests, written from the ISA manual's format
 * tables. Kept separate from hart.c on purpose: a test that encodes
 * with the simulator's own field extraction would prove nothing.
 */
#ifndef TSIM_TEST_ENC_H
#define TSIM_TEST_ENC_H

#include <stdint.h>

static inline uint32_t e_bits(uint32_t v, unsigned hi, unsigned lo)
{
	return (v >> lo) & (0xffffffffu >> (31 - (hi - lo)));
}

static inline uint32_t enc_r(uint32_t opc, uint32_t rd, uint32_t f3,
			     uint32_t rs1, uint32_t rs2, uint32_t f7)
{
	return f7 << 25 | rs2 << 20 | rs1 << 15 | f3 << 12 | rd << 7 | opc;
}

static inline uint32_t enc_i(uint32_t opc, uint32_t rd, uint32_t f3,
			     uint32_t rs1, uint32_t imm)
{
	return e_bits(imm, 11, 0) << 20 | rs1 << 15 | f3 << 12 | rd << 7 | opc;
}

static inline uint32_t enc_s(uint32_t opc, uint32_t f3, uint32_t rs1,
			     uint32_t rs2, uint32_t imm)
{
	return e_bits(imm, 11, 5) << 25 | rs2 << 20 | rs1 << 15 | f3 << 12 |
	       e_bits(imm, 4, 0) << 7 | opc;
}

static inline uint32_t enc_b(uint32_t opc, uint32_t f3, uint32_t rs1,
			     uint32_t rs2, uint32_t imm)
{
	return e_bits(imm, 12, 12) << 31 | e_bits(imm, 10, 5) << 25 |
	       rs2 << 20 | rs1 << 15 | f3 << 12 | e_bits(imm, 4, 1) << 8 |
	       e_bits(imm, 11, 11) << 7 | opc;
}

static inline uint32_t enc_u(uint32_t opc, uint32_t rd, uint32_t imm)
{
	return (imm & 0xfffff000u) | rd << 7 | opc;
}

static inline uint32_t enc_j(uint32_t opc, uint32_t rd, uint32_t imm)
{
	return e_bits(imm, 20, 20) << 31 | e_bits(imm, 10, 1) << 21 |
	       e_bits(imm, 11, 11) << 20 | e_bits(imm, 19, 12) << 12 |
	       rd << 7 | opc;
}

/* Mnemonic helpers for the instructions the tests use most. */
#define ADDI(rd, rs1, imm)  enc_i(0x13, rd, 0, rs1, (uint32_t)(imm))
#define LUI(rd, imm)        enc_u(0x37, rd, (uint32_t)(imm))
#define AUIPC(rd, imm)      enc_u(0x17, rd, (uint32_t)(imm))
#define JAL(rd, off)        enc_j(0x6f, rd, (uint32_t)(off))
#define JALR(rd, rs1, off)  enc_i(0x67, rd, 0, rs1, (uint32_t)(off))
#define SW(rs2, rs1, off)   enc_s(0x23, 2, rs1, rs2, (uint32_t)(off))
#define NOP                 ADDI(0, 0, 0)
#define ECALL               0x00000073u
#define EBREAK              0x00100073u

#endif
