#!/bin/bash
# Install a staged freesce SDK (built by ./build.sh) into a prefix.
# Real copies only -- no symlinks; the single alias is bin/sky, a
# HARDLINK of bin/ee-run.
#
# Usage: ./install.sh [dist] [prefix]
#   dist    staging tree from build.sh    (default ./dist)
#   prefix  installation target           (default /usr/local/freesce)

set -eu

here=$(cd "$(dirname "$0")" && pwd)
DIST=${1:-$here/dist}
PREFIX=${2:-/usr/local/freesce}

if [ ! -f "$DIST/VERSION" ] || [ ! -d "$DIST/bin" ]; then
	echo "no staged SDK in $DIST -- run ./build.sh first" >&2
	exit 1
fi

mkdir -p "$PREFIX"
rsync -a "$DIST"/ "$PREFIX"/

# the only alias: bin/sky = hardlink of bin/ee-run (same inode, no
# dangling-link risk)
rm -f "$PREFIX/bin/sky"
ln "$PREFIX/bin/ee-run" "$PREFIX/bin/sky"

echo "installed freesce SDK into $PREFIX"
cat "$PREFIX/VERSION"
