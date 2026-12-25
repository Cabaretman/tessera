/*
 * RV32I hart model.
 *
 * hart_step() executes one instruction and fills a retirement record.
 * It returns EXC_NONE if the instruction completed. If it raised an
 * exception, the trap has been taken (mepc, mcause, mtval and mstatus
 * written, pc at the mtvec base), the record has trap set and next_pc
 * at the handler, and the cause is returned and left in h->cause with
 * the tval in h->tval.
 *
 * WFI is the one exception to this: with no enabled interrupt pending
 * (mip & mie zero) it cannot complete, and hart_step returns HART_WFI
 * with the hart unchanged and no record.
 *
 * Interrupts are not taken by hart_step. The caller sets mip from the
 * interrupt lines, asks hart_irq() whether one is due, and takes it
 * with hart_interrupt(), which fills a record like a trap.
 *
 * Exception codes are the mcause values from the privileged
 * specification; interrupt codes are those values without bit 31.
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

#define HART_WFI (-2)

enum irq {
	IRQ_MSI = 3,
	IRQ_MTI = 7,
	IRQ_MEI = 11,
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
	bool trap;		/* took an exception instead of completing */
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

/*
 * Whether a trap just taken should end a simulation. Access faults
 * always do: the RTL bus cannot report them, and nothing in this
 * machine expects one. Any other exception does if mtvec is still
 * zero, as at reset: there is no memory at address 0, so no handler
 * has been installed.
 */
bool hart_trap_fatal(const struct hart *h, int cause);

/*
 * The interrupt to take before the next instruction: the highest
 * priority one (MEI, then MSI, then MTI) that is pending and enabled in
 * mie, with mstatus.MIE set. -1 if none.
 */
int hart_irq(const struct hart *h);

/*
 * Take interrupt `irq` in place of the instruction at pc. The record
 * has that instruction (0 if it cannot be fetched), trap set and the
 * handler as next_pc; with vectored mtvec, the handler is at
 * base + 4 * irq.
 */
void hart_interrupt(struct hart *h, struct bus *b, struct retire *r, int irq);

const char *exc_name(int cause);

#endif
