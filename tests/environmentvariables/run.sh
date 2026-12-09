#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT HUP INT TERM
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -pedantic ${CFLAGS:-} \
	-I"$root/modules/environmentvariables" "$root/modules/environmentvariables/env.c" \
	"$root/tests/environmentvariables/env_test.c" -o "$build/env_test"
"$build/env_test"
