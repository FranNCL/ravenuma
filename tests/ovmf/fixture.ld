/* Resolve x86-64 PC-relative relocations as ELF before producing PE/COFF. */
OUTPUT_FORMAT(elf64-x86-64)
ENTRY(efi_main)
IMAGE_BASE = 0x100000;

SECTIONS {
    . = IMAGE_BASE + 0x1000;
    .text : { *(.text .text.*) }
    .rdata ALIGN(0x1000) : { *(.rodata .rodata.*) }
    .data ALIGN(0x1000) : {
        KEEP(*(.reloc_anchor))
        *(.data .data.*)
    }
    .reloc ALIGN(0x1000) : {
        LONG(ADDR(.data) - IMAGE_BASE)  /* 4 KiB page RVA */
        LONG(12)                      /* Size of this relocation block */
        SHORT(0xa000)                 /* IMAGE_REL_BASED_DIR64 at offset 0 */
        SHORT(0)                      /* IMAGE_REL_BASED_ABSOLUTE padding */
    }
    .bss ALIGN(0x1000) : { *(.bss .bss.*) }
    /DISCARD/ : { *(.note*) *(.comment*) }
}
ASSERT(SIZEOF(.data) == 8, "Relocation block expects one pointer");
