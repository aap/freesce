#!/bin/sh
# cpp-parity.sh - standalone repros for the two 2.9-era cpp/cpp-install
# issues found during the RW 3.1 sky2 build (freesce issues.txt #10).
#
#   test 1: SDK-style "<../gcc/ee/include/string.h>" includes fail when
#           the -I include dir is a SYMLINK and the symlink target has
#           no gcc/ee/include sibling.  (Kernel path resolution applies
#           ".." AFTER resolving the symlink, so the ".." lands in the
#           target's namespace.)  SCE's SDK works because its ee/include
#           is a real directory next to a real ee/gcc.  This is an
#           install-layout issue, NOT a cpp bug: /usr/local/freesce/
#           ee/include -> /u/aap/src/freesce/ee/include has no sibling
#           /u/aap/src/freesce/ee/gcc (the toolchain's newlib).  Fix:
#           give the target tree that sibling (symlink to the toolchain
#           build tree) or install ee/include as a real directory.
#
#   test 2: macro line-continuations before CRLF are not joined.  The
#           2.9-era Linux cpp reads bytes verbatim and only treats
#           "<LF>" as a newline, so "\<CR><LF>" breaks the splice.
#           SCE's Linux 2.9 has the same FSF cpp (the wine test in
#           issues.txt used SCE's WINDOWS cpp.exe, whose C runtime
#           translates CRLF - not a fair comparison).  SCE's 3.2 cpp
#           handles CRLF; aap's 2021 RW build used ee-gcc 3.2.  Treat
#           as a 2.9-era limitation; workaround = dos2unix the tree.
#
#   test 3 (control): absolute-path includes resolve.
#   test 4 (control): LF line-continuations join.
#
# Usage: tests/cpp-parity.sh [ee-gcc]   (default: ee-gcc from PATH)
# The fixtures are self-contained (a fake SDK-shaped tree in a temp
# dir), so the test does not depend on where the toolchain is installed.
#
# Expected state today: test 1 RED (layout not fixed yet), test 2 RED
# (2.9 limitation), tests 3-4 green.  Keep this as the regression gate:
# test 1 goes green when the install layout is fixed; test 2 goes green
# only if the cpp is ever taught CRLF.

CC="${1:-ee-gcc}"
TMP="$(mktemp -d /tmp/cpp-parity.XXXXXX)" || exit 1
trap 'rm -rf "$TMP"' 0 1 2 15

fail=0
note() { printf '%s\n' "$*"; }

# fake SDK-shaped layout, mirroring /usr/local/freesce:
#   prefix_include  -> repo/ee/include      (the SYMLINKED -I dir)
#   repo/ee/include                          (symlink target)
#   toolchain/ee/include/string.h            (the "gcc" sibling's newlib)
mkdir -p "$TMP/repo/ee/include" "$TMP/toolchain/ee/include"
printf '#define MAGIC_UP 42\n' > "$TMP/toolchain/ee/include/string.h"
ln -s "$TMP/repo/ee/include" "$TMP/prefix_include"

# ---- test 1: SDK-style ".." include through a symlinked -I dir -----------
printf '#include <../gcc/ee/include/string.h>\nMAGIC_UP\n' > "$TMP/t1.c"
err1=$("$CC" -I"$TMP/prefix_include" -E "$TMP/t1.c" 2>&1 | grep -c 'No such file')
if [ "$err1" -eq 0 ]; then
    note "PASS test 1: SDK-style '..' include resolves (layout consistent)"
else
    note "FAIL test 1: SDK-style '..' include does not resolve - symlinked"
    note "             -I dir has no ../gcc sibling in the target tree"
    fail=1
fi

# ---- test 2: CRLF line-continuation in #define ----------------------------
{ printf '#define FOO(a,b) \\\n ((a)+(b))\nFOO(1,2)\n'; } | sed 's/$/\r/' > "$TMP/t2.c"
out2=$("$CC" -E "$TMP/t2.c" 2>/dev/null | grep -c '( 1 )+( 2 )')
if [ "$out2" -ge 1 ]; then
    note "PASS test 2: CRLF line-continuations join macro definitions"
else
    note "FAIL test 2: CRLF line-continuations break macro definitions"
    fail=1
fi

# ---- test 3 (control): absolute include -----------------------------------
printf '#include "%s"\nMAGIC_UP\n' "$TMP/toolchain/ee/include/string.h" > "$TMP/t3.c"
err3=$("$CC" -E "$TMP/t3.c" 2>&1 | grep -c 'No such file')
if [ "$err3" -eq 0 ]; then
    note "PASS test 3 (control): absolute include resolves"
else
    note "FAIL test 3 (control): absolute include did not resolve"
    fail=1
fi

# ---- test 4 (control): LF line-continuation -------------------------------
printf '#define FOO(a,b) \\\n ((a)+(b))\nFOO(1,2)\n' > "$TMP/t4.c"
out4=$("$CC" -E "$TMP/t4.c" 2>/dev/null | grep -c '( 1 )+( 2 )')
if [ "$out4" -ge 1 ]; then
    note "PASS test 4 (control): LF line-continuations join macro definitions"
else
    note "FAIL test 4 (control): LF line-continuations broken"
    fail=1
fi

if [ "$fail" -eq 0 ]; then
    note "cpp-parity: all tests pass"
    exit 0
else
    note "cpp-parity: tests FAILING - see issues.txt #10"
    exit 1
fi
