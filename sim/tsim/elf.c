#include "elf.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EI_NIDENT     16
#define ELFCLASS32    1
#define ELFDATA2LSB   1
#define EV_CURRENT    1
#define ET_EXEC       2
#define EM_RISCV      243
#define PT_LOAD       1
#define EF_RISCV_RVC  0x1u

#define EHDR_SIZE     52
#define PHDR_SIZE     32

static uint16_t le16(const uint8_t *p)
{
	return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t le32(const uint8_t *p)
{
	return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 |
	       (uint32_t)p[3] << 24;
}

#define FAIL(msg) do { *err = (msg); return -1; } while (0)

int elf_load_mem(struct bus *b, const uint8_t *img, size_t len,
		 uint32_t *entry, const char **err)
{
	if (len < EHDR_SIZE)
		FAIL("file too short for an ELF header");
	if (memcmp(img, "\177ELF", 4) != 0)
		FAIL("not an ELF file");
	if (img[4] != ELFCLASS32)
		FAIL("not a 32-bit ELF file");
	if (img[5] != ELFDATA2LSB)
		FAIL("not a little-endian ELF file");
	if (img[6] != EV_CURRENT)
		FAIL("unsupported ELF version");
	if (le16(img + 16) != ET_EXEC)
		FAIL("not an executable");
	if (le16(img + 18) != EM_RISCV)
		FAIL("not a RISC-V executable");
	if (le32(img + 36) & EF_RISCV_RVC)
		FAIL("compressed instructions are not supported");

	const uint32_t phoff = le32(img + 28);
	const uint16_t phentsize = le16(img + 42);
	const uint16_t phnum = le16(img + 44);

	if (phnum == 0)
		FAIL("no program headers");
	if (phentsize != PHDR_SIZE)
		FAIL("unexpected program header size");
	if (phoff > len || (size_t)phnum * PHDR_SIZE > len - phoff)
		FAIL("program headers extend past end of file");

	for (unsigned i = 0; i < phnum; i++) {
		const uint8_t *ph = img + phoff + (size_t)i * PHDR_SIZE;
		const uint32_t type = le32(ph + 0);
		const uint32_t off = le32(ph + 4);
		const uint32_t paddr = le32(ph + 12);
		const uint32_t filesz = le32(ph + 16);
		const uint32_t memsz = le32(ph + 20);
		uint8_t *dst;

		if (type != PT_LOAD || memsz == 0)
			continue;
		if (filesz > memsz)
			FAIL("segment file size exceeds memory size");
		if (off > len || filesz > len - off)
			FAIL("segment extends past end of file");
		dst = bus_ptr(b, paddr, memsz);
		if (!dst)
			FAIL("segment does not fit in ROM or DRAM");
		memcpy(dst, img + off, filesz);
		memset(dst + filesz, 0, memsz - filesz);
	}

	*entry = le32(img + 24);
	return 0;
}

int elf_load_file(struct bus *b, const char *path, uint32_t *entry,
		  const char **err)
{
	FILE *f = fopen(path, "rb");
	uint8_t *img = NULL;
	long len;
	int ret = -1;

	if (!f)
		FAIL("cannot open file");
	if (fseek(f, 0, SEEK_END) != 0 || (len = ftell(f)) < 0 ||
	    fseek(f, 0, SEEK_SET) != 0) {
		*err = "cannot determine file size";
		goto out;
	}
	img = malloc(len ? (size_t)len : 1);
	if (!img) {
		*err = "out of memory";
		goto out;
	}
	if (fread(img, 1, (size_t)len, f) != (size_t)len) {
		*err = "read error";
		goto out;
	}
	ret = elf_load_mem(b, img, (size_t)len, entry, err);
out:
	free(img);
	fclose(f);
	return ret;
}
