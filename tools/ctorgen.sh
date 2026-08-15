#!/bin/sh
# ctorgen -- collect g++ 2.9's orphaned global constructors/destructors
# into .ctors/.dtors entries.
#
# gcc 2.9 on the EE emits per-file-scope-object registration functions
# but registers none of them (no .ctors/.dtors entries, and its
# collect2 does nothing about them):
#   _GLOBAL_$Ixxx  -- runs the constructors of file-scope C++ objects
#   _GLOBAL_$Dxxx  -- runs the destructors (via the guarded _$_xxx
#                     thunks, idempotent)
# This tool scans the objects and archives given on the command line
# and writes an assembly fragment with .ctors entries for the I
# functions and .dtors entries for the D functions.  freesce's __main
# runs the .ctors entries once at startup; __freesce_run_dtors runs
# the .dtors entries at exit (crt0 registers _fini via atexit).
# Assemble the result and link it between crtbegin.o and your
# objects, before crtend.o.
#
# usage: ctorgen [file.o | file.a ...] > ctorreg.s
#
# Set NM to the cross symbol lister for target files the host nm
# cannot read (mips:5900 etc).
NM=${NM:-nm}

for f in "$@"; do
	"$NM" "$f" 2>/dev/null
done | awk '
	($2 == "T" || $2 == "t") && $3 ~ /^_GLOBAL_\$[ID]/ {
		if ($3 ~ /^_GLOBAL_\$I/) init[++ni] = $3
		else fini[++nf] = $3
	}
	END {
		if (ni) {
			print "\t.section .ctors,\"aw\""
			print "\t.align 2"
			for (i = 1; i <= ni; i++)
				print "\t.word " init[i]
		}
		if (nf) {
			print "\t.section .dtors,\"aw\""
			print "\t.align 2"
			for (i = 1; i <= nf; i++)
				print "\t.word " fini[i]
		}
	}'
