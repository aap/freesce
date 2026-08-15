/* freesce application link script for the PS2 EE.
 *
 * Section layout follows the EE runtime conventions (program text at
 * 0x00100000, _gp at ALIGN(128)+0x7ff0, scratchpad at 0x70000000) so
 * that binaries interoperate with the standard boot environment.
 * Written for the 2.9-era toolchain: plain ld syntax, no
 * EXCLUDE_FILE/SORT; .ctors/.dtors ordered by convention (crtbegin
 * first, crtend last) instead.
 */

_stack_size = 0x00100000;
_stack = -1;
_heap_size = -1;

/* NB: no GROUP(-lgcc) here.  GROUP force-includes every libgcc member,
 * including libgcc2's dead __main/__CTOR_LIST__, which collides with
 * freesce's crtbegin (see lib/crtbegin.s).  Link with the compiler
 * driver, which appends -lgcc normally. */
ENTRY(ENTRYPOINT)
SECTIONS {
	.text 0x00100000 : {
		*(.text)
		*(.text.*)
		*(.gnu.linkonce.t*)
		KEEP(*(.init))
		KEEP(*(.fini))
		QUAD(0)
	}
	.ctors : {
		KEEP(*crtbegin.o(.ctors))
		KEEP(*(.ctors.*))
		KEEP(*(.ctors))
		KEEP(*crtend.o(.ctors))
	}
	.dtors : {
		KEEP(*crtbegin.o(.dtors))
		KEEP(*(.dtors.*))
		KEEP(*(.dtors))
		KEEP(*crtend.o(.dtors))
	}
	.reginfo : { KEEP(*(.reginfo)) }
	.data ALIGN(128) : {
		*(.data)
		*(.data.*)
		*(.gnu.linkonce.d*)
	}
	.rodata ALIGN(128) : {
		*(.rodata)
		*(.rodata.*)
		*(.gnu.linkonce.r*)
	}
	.rdata ALIGN(128) : { *(.rdata) }
	.gcc_except_table ALIGN(128) : { *(.gcc_except_table) }
	_gp = ALIGN(128) + 0x7ff0;
	.lit8 ALIGN(128) : { *(.lit8) }
	.lit4 ALIGN(128) : { *(.lit4) }
	.sdata ALIGN(128) : {
		*(.sdata)
		*(.sdata.*)
		*(.gnu.linkonce.s*)
	}
	.sbss ALIGN(128) : { _fbss = .; *(.sbss) *(.scommon) }
	.bss ALIGN(128) : { *(.bss) }
	end = .;
	_end = .;
	.spad 0x70000000 : {
		*(.spad)
	}
}
