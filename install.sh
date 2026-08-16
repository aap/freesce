#!/bin/bash
# Install a staged freesce SDK (built by ./build.sh) into a prefix.
# Real copies only -- no symlinks, no aliases.
#
# Usage: ./install.sh [dist] [prefix]
#   dist    staging tree from build.sh    (default ./dist)
#   prefix  installation target           (default /usr/local/freesce)

set -eu

here=$(cd "$(dirname "$0")" && pwd)
DIST=${1:-$here/dist}
PREFIX=${2:-/usr/local/freesce}

if [ ! -f "$DIST/VERSION" ] || [ ! -f "$DIST/ee/gcc/bin/ee-gcc" ]; then
	echo "no staged SDK in $DIST -- run ./build.sh first" >&2
	exit 1
fi

mkdir -p "$PREFIX"
rsync -a "$DIST"/ "$PREFIX"/

echo "installed freesce SDK into $PREFIX"
cat "$PREFIX/VERSION"
