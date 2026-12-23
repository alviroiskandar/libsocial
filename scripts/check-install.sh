#!/bin/bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
#
# scripts/check-install.sh <build directory>
#
# Installs the build into a scratch directory below it, moves that, since
# an installed tree should not depend on where it was installed to, and
# builds and runs a program against it through pkg-config and through
# CMake's find_package.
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

# shellcheck disable=SC2046 # the flags are several words
cc -Wall -Wextra -Werror -o "$work/version" "$root/tests/install/version.c" \
	$(pkg-config --cflags --libs libsocial)
check "$work/version"

cmake -S "$root/tests/install" -B "$work/cmake" \
	-DCMAKE_PREFIX_PATH="$work/prefix" >"$work/cmake.log"
cmake --build "$work/cmake" >>"$work/cmake.log"
unset LD_LIBRARY_PATH
check "$work/cmake/version"
