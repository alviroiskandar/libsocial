# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
#
# The target libsocial_flags carries the warnings and the sanitizers, for
# the library and the tests alike. It is never installed: a program that
# uses the library picks its own.

add_library(libsocial_flags INTERFACE)
target_compile_features(libsocial_flags INTERFACE cxx_std_17)

if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
	target_compile_options(libsocial_flags INTERFACE
		-Wall
		-Wextra
		-Wshadow
		-Wcast-qual
		-Wpointer-arith
		-Wformat=2
		-Wundef
		$<$<COMPILE_LANGUAGE:CXX>:-Wnon-virtual-dtor>
		$<$<COMPILE_LANGUAGE:CXX>:-Woverloaded-virtual>)
endif()

if (LIBSOCIAL_WERROR)
	target_compile_options(libsocial_flags INTERFACE -Werror)
endif()

set(libsocial_sanitizers "")
if (LIBSOCIAL_ASAN)
	list(APPEND libsocial_sanitizers address)
endif()
if (LIBSOCIAL_UBSAN)
	list(APPEND libsocial_sanitizers undefined)
endif()
if (libsocial_sanitizers)
	list(JOIN libsocial_sanitizers "," libsocial_sanitizers)
	# A finding has to fail the test that causes it, not only print.
	set(libsocial_sanitize -fsanitize=${libsocial_sanitizers}
	    -fno-sanitize-recover=all -fno-omit-frame-pointer)
	target_compile_options(libsocial_flags INTERFACE ${libsocial_sanitize})
	target_link_options(libsocial_flags INTERFACE ${libsocial_sanitize})
endif()
