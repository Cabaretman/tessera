/*
 * Physical address space for tsim: boot ROM, DRAM and MMIO devices.
 *
 * Accesses must be naturally aligned; alignment is checked by the hart
 * before it reaches the bus, as on the RTL. Devices accept 32-bit
 * accesses only.
 */
#ifndef TSIM_BUS_H
#define TSIM_BUS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ROM_BASE     0x00010000u
#define ROM_SIZE     0x00004000u
#define SYSCON_BASE  0x10004000u
#define SYSCON_SIZE  0x00001000u
#define DRAM_BASE    0x80000000u
#define DRAM_DEFAULT_SIZE (64u << 20)

/* System controller registers, offsets from SYSCON_BASE. */
#define SYSCON_EXIT  0x0 /* W: end simulation, value is the exit status */
#define SYSCON_IRQ   0x8 /* RW: interrupt lines, laid out as in mip */

/* The lines SYSCON_IRQ drives: MSIP, MTIP, MEIP. */
#define SYSCON_IRQ_MASK 0x00000888u

struct syscon {
	bool exited;
	uint32_t exit_code;
	uint32_t irq;
};

struct bus {
	uint8_t *rom;
	uint8_t *dram;
	uint32_t dram_size;
	struct syscon syscon;
};

int bus_init(struct bus *b, uint32_t dram_size);
void bus_free(struct bus *b);

/*
 * Data access. Return 0 on success, -1 on an access fault (unmapped
 * address, write to ROM, or a non-word device access).
 */
int bus_load(struct bus *b, uint32_t addr, unsigned size, uint32_t *val);
int bus_store(struct bus *b, uint32_t addr, unsigned size, uint32_t val);

/* Instruction fetch: memory only, never devices. */
int bus_fetch(struct bus *b, uint32_t addr, uint32_t *inst);

/*
 * Host pointer to [addr, addr + len) if the whole range lies in one
 * memory region (ROM included), else NULL. Used by the loader.
 */
uint8_t *bus_ptr(struct bus *b, uint32_t addr, uint32_t len);

#endif
