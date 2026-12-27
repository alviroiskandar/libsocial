#!/bin/bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
#
# scripts/check-install.sh <build directory>
#
# Installs the build into a scratch directory below it, moves that, since
# an installed tree should not depend on where it was installed to, and
# builds and runs programs, the examples among them, against it through
# pkg-config and through CMake's find_package.
set -eu

build=$(cd "$1" && pwd)
root=$(cd "$(dirname "$0")/.." && pwd)
work=$build/check-install

rm -rf "$work"
mkdir -p "$work"
cmake --install "$build" --prefix "$work/first" >"$work/install.log"
mv "$work/first" "$work/prefix"

# Only our own files: a dependency compiled in must not install its own.
if find "$work/prefix" -type f | grep -v social; then
	echo "check-install: installs the files above, which are not ours" >&2
	exit 1
fi

for notice in COPYING COPYING.simdjson; do
	if [ ! -s "$work/prefix/share/doc/libsocial/$notice" ]; then
		echo "check-install: $notice is not installed" >&2
		exit 1
	fi
done

pc=$(find "$work/prefix" -name libsocial.pc)
libdir=$(dirname "$(dirname "$pc")")
export PKG_CONFIG_PATH=${pc%/*} LD_LIBRARY_PATH=$libdir
want=$(pkg-config --modversion libsocial)

check() {
	local have
	have=$("$1")
	if [ "$have" != "$want" ]; then
		echo "check-install: $1 printed '$have', not '$want'" >&2
		exit 1
	fi
}

# An example works when it refuses what is no link, without a network.
check_example() {
	local said status=0
	said=$("$1" nonsense 2>&1) || status=$?
	if [ "$status" != 1 ] || [[ $said != "not a valid"* ]]; then
		echo "check-install: $1 exited with $status: $said" >&2
		exit 1
	fi
}

read -ra flags <<<"$(pkg-config --cflags --libs libsocial)"
cc -std=c99 -pedantic -Wall -Wextra -Werror -o "$work/version" \
	"$root/tests/install/version.c" "${flags[@]}"
cc -std=c99 -pedantic -Wall -Wextra -Werror -o "$work/fetch_c" \
	"$root/examples/fetch.c" "${flags[@]}"
c++ -std=c++17 -pedantic -Wall -Wextra -Werror -o "$work/fetch_cpp" \
	"$root/examples/fetch.cpp" "${flags[@]}"
check "$work/version"
check_example "$work/fetch_c"
check_example "$work/fetch_cpp"

# crnet is not linked: only a request shows whether the library finds it.
if grep -q '^LIBSOCIAL_CRNET:BOOL=ON' "$build/CMakeCache.txt"; then
	c++ -std=c++17 -o "$work/crnet" -Wl,-rpath,"$libdir" -pthread \
		"$root/tests/network/test_crnet_program.cpp" "${flags[@]}"
	env -u LD_LIBRARY_PATH "$work/crnet" >"$work/crnet.log" || {
		echo "check-install: no request with crnet:" \
			"$(cat "$work/crnet.log")" >&2
		exit 1
	}
fi

# An alias leads to the page it names.
if ! man -M "$work/prefix/share/man" -P cat libsocial_post_text 2>/dev/null |
	grep -q libsocial_post_text; then
	echo "check-install: man does not find libsocial_post_text(3)" >&2
	exit 1
fi

cmake -S "$root/tests/install" -B "$work/cmake" \
	-DCMAKE_PREFIX_PATH="$work/prefix" -DLIBSOCIAL_WANTED="$want" \
	>"$work/cmake.log"
cmake --build "$work/cmake" >>"$work/cmake.log"
unset LD_LIBRARY_PATH
check "$work/cmake/version"
check_example "$work/cmake/fetch_c"
check_example "$work/cmake/fetch_cpp"
