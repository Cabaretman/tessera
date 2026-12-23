/*
 * RV32I hart model.
 *
 * hart_step() executes one instruction. On success it fills a
 * retirement record and returns EXC_NONE. On an exception it leaves
 * architectural state untouched, records the cause and tval, and
 * returns the cause; trap delivery does not exist yet, so the caller
 * decides what to do.
 *
 * Exception codes are the mcause values from the privileged
 * specification so that trap support can use them unchanged.
 */
#ifndef TSIM_HART_H
#define TSIM_HART_H

#include <stdbool.h>
#include <stdint.h>

#include "bus.h"

enum exc {
	EXC_NONE = -1,
	EXC_INST_MISALIGNED = 0,
	EXC_INST_ACCESS = 1,
	EXC_ILLEGAL = 2,
	EXC_BREAKPOINT = 3,
	EXC_LOAD_MISALIGNED = 4,
	EXC_LOAD_ACCESS = 5,
	EXC_STORE_MISALIGNED = 6,
	EXC_STORE_ACCESS = 7,
	EXC_ECALL_M = 11,
};

/* One retired instruction, in the shape of the RTL retirement port. */
struct retire {
	uint32_t pc;
	uint32_t inst;
	uint32_t next_pc;
	unsigned rd;		/* 0 if no register written */
	uint32_t rd_val;
	bool mem;		/* load or store performed */
	bool mem_write;
	unsigned mem_size;
	uint32_t mem_addr;
	uint32_t mem_val;	/* value loaded (before extension) or stored */
};

/*
 * Machine-mode CSRs, with the same set and the same WARL behaviour as
 * the RTL (see ts_csr.sv). mcycle counts one per instruction here.
 */
struct csrs {
	bool mie, mpie;		/* mstatus */
	uint32_t mie_reg;	/* mie */
	uint32_t mtvec;
	uint32_t mcountinhibit;
	uint32_t mscratch, mepc, mcause, mtval;
	uint64_t mcycle, minstret;
};

struct hart {
	uint32_t x[32];
	uint32_t pc;
	uint64_t instret;	/* instructions executed; not minstret */
	int cause;		/* last exception, EXC_NONE if none */
	uint32_t tval;
	struct csrs csr;
	uint64_t mtime;		/* source of the time CSR */
	uint32_t mip;		/* pending interrupts as seen in mip */
};

void hart_reset(struct hart *h, uint32_t pc);
int hart_step(struct hart *h, struct bus *b, struct retire *r);

const char *exc_name(int cause);

#endif
