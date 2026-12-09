#!/bin/sh
set -eu

if [ "$#" -ne 2 ]; then
	echo "Usage: $0 /path/to/hlsdk /path/to/metamod-hl1" >&2
	exit 2
fi
root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT HUP INT TERM
"${CC:-cc}" -m32 -std=c99 -I"$root/amxmodx" -c "$root/amxmodx/entity_data.c" -o "$build/store.o"
"${CXX:-c++}" -m32 -std=c++11 -D_LINUX -DLINUX -DPOSIX -DPAWN_CELL_SIZE=32 \
	-I"$root/amxmodx" -I"$root/public" -I"$root/public/amtl" -I"$root/public/amtl/amtl" \
	-I"$root/third_party/hashing" -I"$root/public/memtools" -I"$root/public/sdk" \
	-I"$1/common" -I"$1/dlls" -I"$1/engine" -I"$1/game_shared" -I"$1/public" -I"$1/pm_shared" \
	-I"$2/metamod" "$root/amxmodx/entity_data_natives.cpp" "$root/tests/entity_data/natives_test.cpp" \
	"$build/store.o" -o "$build/natives_test"
${TEST_RUNNER:-} "$build/natives_test"
