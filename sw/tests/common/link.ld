/*
 * Bare-metal test image layout. Everything runs from DRAM; the boot ROM
 * is not used by ISA tests. Segments start exactly at their link
 * address so the image loads in tsim without page-alignment padding.
 */
OUTPUT_ARCH(riscv)
ENTRY(_start)

MEMORY
{
	DRAM (rwx) : ORIGIN = 0x80000000, LENGTH = 1M
}

SECTIONS
{
	.text : {
		KEEP(*(.text.init))
		*(.text .text.*)
	} > DRAM

	.rodata : ALIGN(16) {
		*(.rodata .rodata.*)
	} > DRAM

	.data : ALIGN(16) {
		*(.data .data.*)
		*(.sdata .sdata.*)
	} > DRAM

	.bss (NOLOAD) : ALIGN(16) {
		*(.sbss .sbss.*)
		*(.bss .bss.*)
		*(COMMON)
	} > DRAM

	. = ALIGN(16);
	__stack_top = ORIGIN(DRAM) + LENGTH(DRAM);

	/DISCARD/ : {
		*(.riscv.attributes)
		*(.comment)
	}
}
