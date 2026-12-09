#!/bin/sh
set -eu

if [ "$#" -ne 1 ]; then
	echo "Usage: $0 /path/to/environmentvariables_amxx_i386.so" >&2
	exit 2
fi
root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT HUP INT TERM
"${CXX:-c++}" -std=c++11 -m32 -D_LINUX -DLINUX -DPOSIX -DPAWN_CELL_SIZE=32 -DHAVE_STDINT_H \
	-I"$root/modules/environmentvariables" -I"$root/public/sdk" -I"$root/public" \
	"$root/tests/environmentvariables/module_test.cpp" -ldl -o "$build/module_test"
${TEST_RUNNER:-} "$build/module_test" "$1"
