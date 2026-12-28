/* SPDX-License-Identifier: Apache-2.0 */
/* Standalone entry-point image. A board's reset vector, drivers and startup are extra. */
ENTRY(g_say)
EXTERN(g_bytes)
MEMORY {
 FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 512K
 SRAM (rw)  : ORIGIN = 0x20000000, LENGTH = 256K
}
SECTIONS {
 .text : { *(.text .text.* .gnu.linkonce.t.*) } > FLASH
 .rodata : { *(.rodata .rodata.* .gnu.linkonce.r.*) } > FLASH
 .data : { *(.data .data.*) } > SRAM AT> FLASH
 .bss (NOLOAD) : { *(.bss .bss.*) *(COMMON) } > SRAM
 .ARM.attributes 0 : { *(.ARM.attributes) }
 /DISCARD/ : { *(.comment .note.* .eh_frame .ARM.exidx* .ARM.extab*) }
}
