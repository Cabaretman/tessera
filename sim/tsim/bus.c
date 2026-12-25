#include "bus.h"

#include <stdlib.h>
#include <string.h>

int bus_init(struct bus *b, uint32_t dram_size)
{
	memset(b, 0, sizeof(*b));
	if (dram_size == 0 || dram_size > 0x80000000u)
		return -1;
	b->rom = calloc(1, ROM_SIZE);
	b->dram = calloc(1, dram_size);
	if (!b->rom || !b->dram) {
		bus_free(b);
		return -1;
	}
	b->dram_size = dram_size;
	return 0;
}

void bus_free(struct bus *b)
{
	free(b->rom);
	free(b->dram);
	b->rom = NULL;
	b->dram = NULL;
}

static int in_range(uint32_t addr, uint32_t len, uint32_t base, uint32_t size)
{
	return addr >= base && addr - base <= size && len <= size - (addr - base);
}

uint8_t *bus_ptr(struct bus *b, uint32_t addr, uint32_t len)
{
	if (in_range(addr, len, ROM_BASE, ROM_SIZE))
		return b->rom + (addr - ROM_BASE);
	if (in_range(addr, len, DRAM_BASE, b->dram_size))
		return b->dram + (addr - DRAM_BASE);
	return NULL;
}

static uint32_t rd_le(const uint8_t *p, unsigned size)
{
	uint32_t v = 0;

	for (unsigned i = 0; i < size; i++)
		v |= (uint32_t)p[i] << (8 * i);
	return v;
}

static void wr_le(uint8_t *p, unsigned size, uint32_t v)
{
	for (unsigned i = 0; i < size; i++)
		p[i] = (uint8_t)(v >> (8 * i));
}

static int syscon_load(struct syscon *s, uint32_t off, uint32_t *val)
{
	switch (off) {
	case SYSCON_EXIT:
		*val = 0;
		return 0;
	case SYSCON_IRQ:
		*val = s->irq;
		return 0;
	default:
		return -1;
	}
}

static int syscon_store(struct syscon *s, uint32_t off, uint32_t val)
{
	switch (off) {
	case SYSCON_EXIT:
		s->exited = true;
		s->exit_code = val;
		return 0;
	case SYSCON_IRQ:
		s->irq = val & SYSCON_IRQ_MASK;
		return 0;
	default:
		return -1;
	}
}

int bus_load(struct bus *b, uint32_t addr, unsigned size, uint32_t *val)
{
	const uint8_t *p = bus_ptr(b, addr, size);

	if (p) {
		*val = rd_le(p, size);
		return 0;
	}
	if (size == 4 && in_range(addr, 4, SYSCON_BASE, SYSCON_SIZE))
		return syscon_load(&b->syscon, addr - SYSCON_BASE, val);
	return -1;
}

int bus_store(struct bus *b, uint32_t addr, unsigned size, uint32_t val)
{
	if (in_range(addr, size, DRAM_BASE, b->dram_size)) {
		wr_le(b->dram + (addr - DRAM_BASE), size, val);
		return 0;
	}
	if (size == 4 && in_range(addr, 4, SYSCON_BASE, SYSCON_SIZE))
		return syscon_store(&b->syscon, addr - SYSCON_BASE, val);
	return -1;
}

int bus_fetch(struct bus *b, uint32_t addr, uint32_t *inst)
{
	const uint8_t *p = bus_ptr(b, addr, 4);

	if (!p)
		return -1;
	*inst = rd_le(p, 4);
	return 0;
}
