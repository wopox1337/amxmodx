#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT HUP INT TERM
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic ${CFLAGS:-} \
	-I"$root/amxmodx" "$root/amxmodx/entity_data.c" "$root/tests/entity_data/store_test.c" \
	-o "$build/store_test"
"$build/store_test"
