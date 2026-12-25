/*
 * tsim: Tessera reference instruction-set simulator.
 *
 * Exit status:
 *   0-255  value written to the system controller EXIT register
 *          (low 8 bits)
 *   2      usage or load error
 *   3      fatal trap (see hart_trap_fatal), an interrupt with no
 *          handler, or a WFI that nothing can wake
 *   124    instruction limit reached
 *
 * Status 2 and 3 overlap the guest's range; the message on stderr
 * distinguishes them.
 */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bus.h"
#include "elf.h"
#include "hart.h"

#define EXIT_USAGE     2
#define EXIT_EXCEPTION 3
#define EXIT_LIMIT     124

static void usage(FILE *f)
{
	fprintf(f,
		"usage: tsim [options] program.elf\n"
		"  --trace           print each retired instruction\n"
		"  --max-insns=N     stop after N instructions (default 1e9, 0 = none)\n"
		"  --dram=MiB        DRAM size in MiB (default 64)\n");
}

static void trace(FILE *f, uint64_t n, const struct retire *r, int cause)
{
	fprintf(f, "%10" PRIu64 " %08" PRIx32 " %08" PRIx32, n, r->pc, r->inst);
	if (r->trap)
		fprintf(f, " trap: %s, to %08" PRIx32,
			cause == EXC_NONE ? "interrupt" : exc_name(cause),
			r->next_pc);
	if (r->rd)
		fprintf(f, " x%-2u %08" PRIx32, r->rd, r->rd_val);
	if (r->mem)
		fprintf(f, " mem %08" PRIx32 " %s %0*" PRIx32, r->mem_addr,
			r->mem_write ? "<-" : "->", (int)(2 * r->mem_size),
			r->mem_val);
	fputc('\n', f);
}

static int parse_u64(const char *s, uint64_t *v)
{
	char *end;

	*v = strtoull(s, &end, 0);
	return *s == '\0' || *end != '\0' ? -1 : 0;
}

int main(int argc, char **argv)
{
	const char *path = NULL, *err;
	uint64_t max_insns = 1000000000ull, dram_mib = 64;
	int do_trace = 0, status;
	struct bus bus;
	struct hart hart;
	struct retire r;
	uint32_t entry;

	for (int i = 1; i < argc; i++) {
		const char *a = argv[i];

		if (!strcmp(a, "--trace")) {
			do_trace = 1;
		} else if (!strncmp(a, "--max-insns=", 12)) {
			if (parse_u64(a + 12, &max_insns))
				goto bad;
		} else if (!strncmp(a, "--dram=", 7)) {
			if (parse_u64(a + 7, &dram_mib) || dram_mib == 0 ||
			    dram_mib > 2048)
				goto bad;
		} else if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
			usage(stdout);
			return 0;
		} else if (a[0] == '-' || path) {
			goto bad;
		} else {
			path = a;
		}
	}
	if (!path)
		goto bad;

	if (bus_init(&bus, (uint32_t)(dram_mib << 20))) {
		fprintf(stderr, "tsim: cannot allocate %" PRIu64 " MiB DRAM\n",
			dram_mib);
		return EXIT_USAGE;
	}
	if (elf_load_file(&bus, path, &entry, &err)) {
		fprintf(stderr, "tsim: %s: %s\n", path, err);
		bus_free(&bus);
		return EXIT_USAGE;
	}

	hart_reset(&hart, entry);
	for (;;) {
		if (max_insns && hart.instret >= max_insns) {
			fprintf(stderr, "tsim: instruction limit reached at pc %08"
				PRIx32 "\n", hart.pc);
			status = EXIT_LIMIT;
			break;
		}
		/*
		 * Interrupts are taken between instructions, as soon as one is
		 * pending and enabled. The only source is the syscon IRQ
		 * register, so a WFI with nothing to wake it would wait
		 * forever.
		 */
		hart.mip = bus.syscon.irq;
		const int irq = hart_irq(&hart);
		if (irq >= 0) {
			hart_interrupt(&hart, &bus, &r, irq);
			if (do_trace)
				trace(stdout, hart.instret - 1, &r,
				      EXC_NONE);
			if ((hart.csr.mtvec & ~3u) == 0) {
				fprintf(stderr, "tsim: interrupt %d at pc %08"
					PRIx32 " with no handler\n", irq, r.pc);
				status = EXIT_EXCEPTION;
				break;
			}
			continue;
		}

		const int cause = hart_step(&hart, &bus, &r);

		if (cause == HART_WFI) {
			fprintf(stderr, "tsim: wfi at pc %08" PRIx32
				" with nothing to wake it\n", hart.pc);
			status = EXIT_EXCEPTION;
			break;
		}
		if (do_trace)
			trace(stdout, hart.instret - 1, &r, cause);
		if (hart_trap_fatal(&hart, cause)) {
			fprintf(stderr, "tsim: %s at pc %08" PRIx32
				" (tval %08" PRIx32 ")\n",
				exc_name(cause), r.pc, hart.tval);
			status = EXIT_EXCEPTION;
			break;
		}
		if (bus.syscon.exited) {
			status = (int)(bus.syscon.exit_code & 0xff);
			break;
		}
	}

	bus_free(&bus);
	return status;

bad:
	usage(stderr);
	return EXIT_USAGE;
}
