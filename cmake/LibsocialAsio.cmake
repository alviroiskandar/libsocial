# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
#
# The HTTP client made with Asio, which the option LIBSOCIAL_ASIO adds to
# the library.

find_package(ZLIB QUIET)
if (NOT ZLIB_FOUND)
	message(FATAL_ERROR
		"LIBSOCIAL_ASIO needs zlib with its headers. On Debian and "
		"Ubuntu, install zlib1g-dev; for a copy elsewhere, set "
		"ZLIB_ROOT.")
endif()

target_sources(libsocial_objects PRIVATE
	src/libsocial/http/asio_answer.cpp
	src/libsocial/http/asio_proxy.cpp)
target_link_libraries(libsocial_objects PRIVATE ZLIB::ZLIB)
target_link_libraries(libsocial PRIVATE ZLIB::ZLIB)
