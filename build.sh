#!/bin/bash
# Build the complete freesce PS2 SDK from source into a staging prefix:
#   - ee-gcc 2.9 toolchain (binutils, gas, ld, VU assembler, gcc/g++)
#   - newlib (libc/libm + headers, Sony's r5900/sysmec port)
#   - the SKY simulator (ee-run) + ee-gdb (gdb 4.17-sky-990430)
#   - libgloss (libidt.a + sky.ld/r5900.ld linker scripts)
#   - the IOP toolchain (mipsel-scei-elfl: gcc 2.8.1 + binutils 2.9.1)
#   - the freesce IOP module tools (ioplibgen/ioplibld/iopfixup/...) +
#     the freesce specs (make-specs) + IOP crt0.o
#   - the freesce EE libraries, crt objects and kernel layer
#   - the sample programs
# then runs the regression suite against the staged prefix and packages
# everything as a relocatable tarball.
#
# This script writes ONLY into PREFIX (default ./dist).  Run
# ./install.sh [prefix] afterwards to copy the staging tree to the real
# location (default /usr/local/freesce).  Nothing here touches
# /usr/local.
#
# Usage:
#   ./build.sh [--prefix DIR] [--jobs N] [--force] [--no-tests]
#              [--no-package] [--skip-toolchain] [--skip-sim] [--skip-iop]
#
#   --prefix DIR    staging prefix (default: ./dist).  The result is
#                   RELOCATABLE: both gcc drivers resolve their exec
#                   prefix from argv[0], so the tree (or the tarball)
#                   can be moved anywhere; put $PREFIX/ee/gcc/bin and
#                   $PREFIX/iop/gcc/bin on PATH.
#   --force         rebuild the toolchains/sim/gdb even if present
#   --no-tests      skip the regression suite
#   --no-package    skip the tarball
#
# Sources (defaults; any can be overridden with a local path for
# offline builds):
#   EE_GCC_REPO     https://github.com/aap/ee-gcc.git
#     branch EE_GCC_TOOLCHAIN_BRANCH (2.9-ee-991111-01)  the EE toolchain
#     branch EE_GCC_SKY_BRANCH      (2.9-sky-990430)     sim + gdb + tests
#     (EE_GCC_SKY_REPO defaults to EE_GCC_REPO; set it to split)
#   IOP_GCC_REPO    https://github.com/aap/iop-gcc.git
#     branch IOP_GCC_BRANCH (gcc-2.8.1)                  the IOP toolchain
# Pin commits with *_COMMIT (CI pins these).
#
# Toolchain and sim stages are idempotent: existing outputs in PREFIX
# are left alone, so a CI cache of the prefix skips the slow parts.
# The freesce libraries, install, tests and package stages always run.

set -eu
set -o pipefail

here=$(cd "$(dirname "$0")" && pwd)
PREFIX=$(realpath "${PREFIX:-$here/dist}")
JOBS=${JOBS:-$(nproc)}
FORCE=${FORCE:-}
RUN_TESTS=${RUN_TESTS:-1}
MAKE_PACKAGE=${MAKE_PACKAGE:-1}
SKIP_TOOLCHAIN=${SKIP_TOOLCHAIN:-}
SKIP_SIM=${SKIP_SIM:-}
SKIP_IOP=${SKIP_IOP:-}
SRC=${SRC:-$here/src}

# Sources: ONE base URL for everything, so moving to a different org
# or host is a single override (REPO_BASE=git.papnet.eu/ps2/... or a
# local path prefix).  Defaults are aap's forks of the GirianSeed
# upstreams.  The per-repo vars still accept full URLs or LOCAL PATHS
# for offline builds.  A checkout already present under SRC/ is used
# as-is -- fetch_sources only clones when it is missing.
REPO_BASE=${REPO_BASE:-https://github.com/aap}
EE_GCC_REPO=${EE_GCC_REPO:-$REPO_BASE/ee-gcc.git}
EE_GCC_TOOLCHAIN_BRANCH=${EE_GCC_TOOLCHAIN_BRANCH:-2.9-ee-991111-01}
EE_GCC_SKY_BRANCH=${EE_GCC_SKY_BRANCH:-2.9-sky-990430}
EE_GCC_SKY_REPO=${EE_GCC_SKY_REPO:-$EE_GCC_REPO}
EE_GCC_TOOLCHAIN_COMMIT=${EE_GCC_TOOLCHAIN_COMMIT:-}
EE_GCC_SKY_COMMIT=${EE_GCC_SKY_COMMIT:-}
IOP_GCC_REPO=${IOP_GCC_REPO:-$REPO_BASE/iop-gcc.git}
IOP_GCC_BRANCH=${IOP_GCC_BRANCH:-gcc-2.8.1}
IOP_GCC_COMMIT=${IOP_GCC_COMMIT:-}

# Host compiler flags for the 1990s sources under modern gcc.
export CC="gcc -std=gnu89 -fcommon -Wno-implicit-int -Wno-implicit-function-declaration -Wno-incompatible-pointer-types -Wno-int-conversion -Wno-return-mismatch"
export CXX="g++ -std=gnu++98 -fpermissive -Wno-deprecated -Wno-narrowing"

CONFIGURE_HOST="--host=i686-pc-linux-gnu --build=i686-pc-linux-gnu --disable-nls --disable-gdbtk"

die_log() {
	echo "FAILED: $1"
	tail -30 "$2" 2>/dev/null
	exit 1
}

have() { [ -e "$1" ]; }

fetch_sources() {
	mkdir -p "$SRC"
	# -e, not -d: linked worktrees have .git as a FILE.  Anything
	# present is used as-is -- no fetch, no URL needed.
	if [ ! -e "$SRC/toolchain/.git" ]; then
		git clone -q --branch "$EE_GCC_TOOLCHAIN_BRANCH" \
			"$EE_GCC_REPO" "$SRC/toolchain"
	fi
	if [ ! -e "$SRC/sky/.git" ]; then
		git clone -q --branch "$EE_GCC_SKY_BRANCH" \
			"$EE_GCC_SKY_REPO" "$SRC/sky"
	fi
	if [ ! -e "$SRC/iop/.git" ]; then
		git clone -q --branch "$IOP_GCC_BRANCH" \
			"$IOP_GCC_REPO" "$SRC/iop"
	fi
	if [ -n "$EE_GCC_TOOLCHAIN_COMMIT" ]; then
		git -C "$SRC/toolchain" checkout -q --detach "$EE_GCC_TOOLCHAIN_COMMIT"
	fi
	if [ -n "$EE_GCC_SKY_COMMIT" ]; then
		git -C "$SRC/sky" checkout -q --detach "$EE_GCC_SKY_COMMIT"
	fi
	if [ -n "$IOP_GCC_COMMIT" ]; then
		git -C "$SRC/iop" checkout -q --detach "$IOP_GCC_COMMIT"
	fi
}

build_toolchain() {
	if [ -n "$SKIP_TOOLCHAIN" ]; then
		echo "toolchain: skipped (--skip-toolchain)"
		return
	fi
	if have "$PREFIX/ee/gcc/bin/ee-gcc" && have "$PREFIX/ee/gcc/bin/ee-g++" && \
	   have "$PREFIX/ee/gcc/bin/ee-dvp-as" && \
	   have "$PREFIX/ee/gcc/ee/lib/libc.a" && [ -z "$FORCE" ]; then
		echo "toolchain: already built in $PREFIX/ee/gcc (use --force to rebuild)"
		return
	fi
	echo "== toolchain: configure + build binutils/gas/ld + gcc (C/C++) =="
	cd "$SRC/toolchain"
	mkdir -p build && cd build
	../configure --target=ee --prefix="$PREFIX/ee/gcc" $CONFIGURE_HOST \
		> configure.log 2>&1 || die_log "configure ee-gcc" configure.log
	make all-gas all-ld all-binutils all-dvp-gas -j"$JOBS" \
		> make-binu.log 2>&1 || die_log "binutils/gas/ld build" make-binu.log
	make all-gcc LANGUAGES=c -j"$JOBS" \
		> make-gcc.log 2>&1 || die_log "gcc (C) build" make-gcc.log
	make all-gcc LANGUAGES=c++ -j"$JOBS" \
		> make-gxx.log 2>&1 || die_log "gcc (C++) build" make-gxx.log
	make install-gas install-ld install-binutils install-gcc \
		> install.log 2>&1 || die_log "ee-gcc install" install.log

	echo "== newlib (libc/libm + headers, Sony's r5900/sysmec port) =="
	make all-target-newlib -j"$JOBS" \
		> make-newlib.log 2>&1 || die_log "newlib build" make-newlib.log
	make install-target-newlib \
		> install-newlib.log 2>&1 || die_log "newlib install" install-newlib.log

	echo "== dvp-as: separate one-tree configure, target ee-dvp =="
	cd "$SRC/toolchain"
	mkdir -p build-dvp && cd build-dvp
	../configure --target=ee-dvp --prefix="$PREFIX/ee/gcc" $CONFIGURE_HOST \
		> configure.log 2>&1 || die_log "configure ee-dvp" configure.log
	make all-gas -j"$JOBS" \
		> make-gas.log 2>&1 || die_log "dvp-as build" make-gas.log
	make install-gas > install.log 2>&1 || die_log "dvp-as install" install.log
}

build_sim() {
	if [ -n "$SKIP_SIM" ]; then
		echo "sim: skipped (--skip-sim)"
		return
	fi
	if have "$PREFIX/ee/gcc/bin/ee-run" && [ -z "$FORCE" ]; then
		echo "sim: already built in $PREFIX/ee/gcc/bin/ee-run (use --force to rebuild)"
		return
	fi
	echo "== SKY simulator =="
	cd "$SRC/sky"
	mkdir -p build && cd build
	../configure --target=mips64r5900-sky-elf $CONFIGURE_HOST \
		> configure.log 2>&1 || die_log "configure sky sim" configure.log
	make all-sim -j"$JOBS" \
		> make-sim.log 2>&1 || die_log "sim build" make-sim.log
	# SCE's toolchain naming: the simulator runner is ee-run, installed
	# in ee/gcc/bin next to the compiler (EB-S8220's SCE/EE/GCC/bin
	# layout).  "sky" was never an original name -- no alias.
	mkdir -p "$PREFIX/ee/gcc/bin"
	cp sim/mips/run "$PREFIX/ee/gcc/bin/ee-run"
}

build_gdb() {
	if [ -n "$SKIP_SIM" ]; then
		echo "gdb: skipped (--skip-sim; gdb lives in the sim's configured tree)"
		return
	fi
	if have "$PREFIX/ee/gcc/bin/ee-gdb" && [ -z "$FORCE" ]; then
		echo "gdb: already built in $PREFIX/ee/gcc/bin/ee-gdb (use --force to rebuild)"
		return
	fi
	echo "== ee-gdb (4.17-sky-990430, SKY sim built in) =="
	cd "$SRC/sky/build"
	make -C gdb -j"$JOBS" \
		> make-gdb.log 2>&1 || die_log "gdb build" make-gdb.log
	mkdir -p "$PREFIX/ee/gcc/bin"
	cp gdb/gdb "$PREFIX/ee/gcc/bin/ee-gdb"
}

build_libgloss() {
	# libidt.a (IDT monitor support lib that sky.ld's GROUP references)
	# + the SCE-named linker scripts.  Built with the ee toolchain.
	if [ -n "$SKIP_SIM" ]; then
		echo "libgloss: skipped (--skip-sim; needs $SRC/sky)"
		return
	fi
	echo "== libgloss (libidt.a + sky.ld/r5900.ld) =="
	cd "$SRC/sky/libgloss"
	rm -rf build-libgloss
	mkdir build-libgloss && cd build-libgloss
	PATH="$PREFIX/ee/gcc/bin:$PATH" \
	CC_FOR_TARGET=ee-gcc AR_FOR_TARGET=ee-ar RANLIB_FOR_TARGET=ee-ranlib \
		../configure --target=mips64r5900-sky-elf $CONFIGURE_HOST \
		> configure.log 2>&1 || die_log "configure libgloss" configure.log
	PATH="$PREFIX/ee/gcc/bin:$PATH" \
		make -C mips -j"$JOBS" CC=ee-gcc AR=ee-ar RANLIB=ee-ranlib \
		> make.log 2>&1 || die_log "libgloss build" make.log
	mkdir -p "$PREFIX/ee/lib"
	cp mips/libidt.a "$PREFIX/ee/lib/"
}

build_iop_toolchain() {
	if [ -n "$SKIP_IOP" ]; then
		echo "iop toolchain: skipped (--skip-iop)"
		return
	fi
	IOP_PREFIX="$PREFIX/iop/gcc"
	if have "$IOP_PREFIX/bin/iop-gcc" && have "$IOP_PREFIX/bin/iop-as" && \
	   have "$IOP_PREFIX/bin/mipsel-scei-elfl-ld" && [ -z "$FORCE" ]; then
		echo "iop toolchain: already built in $IOP_PREFIX (use --force to rebuild)"
		return
	fi
	echo "== IOP binutils 2.9.1 =="
	cd "$SRC/iop/binutils-2.9.1"
	[ -f config.status ] || ./configure --target=mipsel-scei-elfl \
		--prefix="$IOP_PREFIX" $CONFIGURE_HOST \
		> configure.log 2>&1 || die_log "configure iop binutils" configure.log
	make -j"$JOBS" > make.log 2>&1 || die_log "iop binutils build" make.log
	make install > install.log 2>&1 || die_log "iop binutils install" install.log

	echo "== IOP gcc 2.8.1 =="
	cd "$SRC/iop/gcc-2.8.1"
	[ -f config.status ] || ./configure --target=mipsel-scei-elfl \
		--prefix="$IOP_PREFIX" $CONFIGURE_HOST \
		> configure.log 2>&1 || die_log "configure iop gcc" configure.log
	# Pre-generated parser files: a fresh checkout can stamp the
	# .gperf/.y sources a hair NEWER than the generated .c/.h, and gcc
	# 2.8.1 then tries to regenerate them -- but bison/gperf are not
	# host dependencies.  Touch the generated ones so make leaves them
	# alone (same fix the development worktree needed).
	touch c-gperf.h c-parse.c c-parse.h cexp.c objc/objc-parse.c cp/parse.c
	make -j"$JOBS" > make.log 2>&1 || die_log "iop gcc build" make.log
	# make install dies at docs/makeinfo (rc=2, known); everything
	# useful is installed before that point.
	set +e
	make install > install.log 2>&1
	rc=$?
	set -e
	{ [ "$rc" = 0 ] || [ "$rc" = 2 ]; } \
		|| die_log "iop gcc install (rc=$rc)" install.log
	[ -f "$IOP_PREFIX/bin/mipsel-scei-elfl-gcc" ] || \
		cp xgcc "$IOP_PREFIX/bin/mipsel-scei-elfl-gcc"

	echo "== IOP tool naming (iop-* convenience links) =="
	for t in gcc as ld ar nm objcopy objdump ranlib size strings strip \
		 addr2line c++filt; do
		ln -sf "mipsel-scei-elfl-$t" "$IOP_PREFIX/bin/iop-$t"
	done
}

build_iop_extras() {
	# The freesce specs (IOP module pipeline), the module tools, and
	# crt0.o.  make-specs needs the ORIGINAL specs kept as specs.orig.
	if [ -n "$SKIP_IOP" ]; then
		echo "iop extras: skipped (--skip-iop)"
		return
	fi
	echo "== IOP extras: specs + tools + crt0 =="
	GCCLIB="$PREFIX/iop/gcc/lib/gcc-lib/mipsel-scei-elfl/2.8.1"
	[ -f "$GCCLIB/specs.orig" ] || cp "$GCCLIB/specs" "$GCCLIB/specs.orig"
	python3 "$here/iop/tools/make-specs.py" "$GCCLIB" \
		|| die_log "make-specs" /dev/null
	mkdir -p "$PREFIX/iop/bin" "$PREFIX/iop/gcc/mipsel-scei-elfl/lib"
	for t in ioplibgen ioplibld iopfixup iopcdtorsgen iop-path-setup \
		 ioplibdump bin2elf; do
		install -m755 "$here/iop/tools/$t" "$PREFIX/iop/bin/"
	done
	"$PREFIX/iop/gcc/bin/iop-gcc" -G0 -O2 \
		-c "$here/iop/crt0.c" -o "$PREFIX/iop/gcc/mipsel-scei-elfl/lib/crt0.o" \
		|| die_log "iop crt0 build" /dev/null
}

build_libs() {
	echo "== freesce libraries + crt (fresh toolchain: $PREFIX/ee/gcc/bin) =="
	cd "$here"
	# clean first: archives are merged with `ar r`, so switching
	# TOOLCHAIN on a dirty tree produces ABI-mixed members that the
	# 2.9-era ld refuses ("linking abicalls files with non-abicalls").
	make clean > /dev/null 2>&1 || true
	make FSDK="$PREFIX" ${MAKE_VARS:-} -j"$JOBS" > make-libs.log 2>&1 \
		|| die_log "freesce libs build" make-libs.log
}

install_sdk() {
	echo "== install to $PREFIX =="
	rm -rf "$PREFIX/ee/lib" "$PREFIX/ee/include" "$PREFIX/ee/bin"
	mkdir -p "$PREFIX/ee/lib" "$PREFIX/ee/include" "$PREFIX/ee/bin"
	# libraries + the crt objects needed standalone for -nostartfiles
	# links; library member objects stay inside their archives
	cp "$here"/ee/lib/*.a "$here"/ee/lib/crt*.o "$here"/ee/lib/app.cmd "$PREFIX/ee/lib/"
	cp "$here"/ee/include/*.h "$PREFIX/ee/include/"
	# SCE-named linker scripts (libgloss): sky.ld for SKY-sim targets,
	# r5900.ld for the hardware; libidt.a is what sky.ld's GROUP(-lidt)
	# resolves to, so it must survive the ee/lib refresh above.
	if [ -d "$SRC/sky/libgloss" ]; then
		cp "$SRC/sky/libgloss/mips/"*.ld "$PREFIX/ee/lib/"
		# built by build_libgloss into the build subdir
		[ -f "$SRC/sky/libgloss/build-libgloss/mips/libidt.a" ] && \
			cp "$SRC/sky/libgloss/build-libgloss/mips/libidt.a" \
				"$PREFIX/ee/lib/"
	fi
	cp "$here"/tools/ctorgen.sh "$PREFIX/ee/bin/ctorgen"
	rm -rf "$PREFIX/ee/sample"
	cp -r "$here"/ee/sample "$PREFIX/ee/sample"
	{
		echo "freesce-ee built $(date -u +%Y-%m-%d)"
		echo "toolchain commit $(git -C "$SRC/toolchain" rev-parse HEAD)"
		echo "sim commit       $(git -C "$SRC/sky" rev-parse HEAD)"
		echo "iop commit       $(git -C "$SRC/iop" rev-parse HEAD)"
	} > "$PREFIX/VERSION"
}

run_tests() {
	[ "$RUN_TESTS" = 1 ] || { echo "tests: skipped (--no-tests)"; return; }
	export PATH="$PREFIX/ee/gcc/bin:$PATH"
	echo "== regression: t1-t4 =="
	(cd "$SRC/sky/tests" && ./run-all.sh "$PREFIX/ee/gcc/bin/ee-run")
	echo "== regression: t5 full crt chain =="
	(cd "$SRC/sky/tests/t5_crt" && \
		F="$PREFIX/ee/lib" CTORGEN="$PREFIX/ee/bin/ctorgen" NM=ee-nm ./t5.sh)
	echo "== sample: ee/sample/sky/hello =="
	(cd "$PREFIX/ee/sample/sky/hello" && make clean >/dev/null && \
		make F="$PREFIX/ee/lib" SIM="$PREFIX/ee/gcc/bin/ee-run" run)
	if [ -z "$SKIP_IOP" ]; then
		echo "== iop toolchain smoke (compile/assemble, no link) =="
		export PATH="$PREFIX/iop/gcc/bin:$PATH"
		printf 'int f(int x){return x+1;}\n' | \
			iop-gcc -G0 -O2 -x c -c - -o /tmp/iop-smoke.o \
			|| die_log "iop compile smoke" /dev/null
		iop-nm /tmp/iop-smoke.o | grep -q " T f" \
			|| die_log "iop nm smoke" /dev/null
		rm -f /tmp/iop-smoke.o
	fi
}

make_package() {
	[ "$MAKE_PACKAGE" = 1 ] || { echo "package: skipped (--no-package)"; return; }
	echo "== package =="
	# the regression suite built inside the installed sample; don't ship
	# those artifacts
	(cd "$PREFIX/ee/sample/sky/hello" && make clean >/dev/null 2>&1 || true)
	tar -C "$PREFIX" -czf "$here/freesce-ee.tar.gz" .
	echo "wrote $here/freesce-ee.tar.gz"
}

# -- argument handling (long options only, keep it simple)
while [ $# -gt 0 ]; do
	case "$1" in
	--prefix) PREFIX=$(realpath "$2"); shift 2 ;;
	--jobs) JOBS=$2; shift 2 ;;
	--force) FORCE=1; shift ;;
	--no-tests) RUN_TESTS=0; shift ;;
	--no-package) MAKE_PACKAGE=0; shift ;;
	--skip-toolchain) SKIP_TOOLCHAIN=1; shift ;;
	--skip-sim) SKIP_SIM=1; shift ;;
	--skip-iop) SKIP_IOP=1; shift ;;
	*) echo "unknown option: $1" >&2; exit 2 ;;
	esac
done

echo "prefix: $PREFIX (jobs: $JOBS)"
fetch_sources
build_toolchain
build_sim
build_gdb
build_libgloss
build_iop_toolchain
build_iop_extras
build_libs
install_sdk
run_tests
make_package
echo "DONE"
