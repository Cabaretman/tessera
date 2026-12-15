/*
 * ELF32 loader for little-endian RISC-V executables.
 *
 * Fields are decoded byte by byte, so the loader does not depend on
 * host endianness or the host <elf.h>. PT_LOAD segments are placed at
 * their physical address; the tail between p_filesz and p_memsz is
 * zeroed.
 */
#ifndef TSIM_ELF_H
#define TSIM_ELF_H

#include <stddef.h>
#include <stdint.h>

#include "bus.h"

/*
 * Load an image held in memory. On failure returns -1 and points *err
 * at a static description.
 */
int elf_load_mem(struct bus *b, const uint8_t *img, size_t len,
		 uint32_t *entry, const char **err);

int elf_load_file(struct bus *b, const char *path, uint32_t *entry,
		  const char **err);

#endif
