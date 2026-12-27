# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
#
# A project of its own that uses an installed libsocial, for
# scripts/check-install.sh.

cmake_minimum_required(VERSION 3.22)
project(libsocial_install_test LANGUAGES C CXX)

# The version that check-install.sh has installed.
find_package(libsocial ${LIBSOCIAL_WANTED} REQUIRED CONFIG)

add_executable(version version.c)
target_link_libraries(version PRIVATE libsocial::libsocial)

set(examples "${CMAKE_CURRENT_SOURCE_DIR}/../../examples")
add_executable(fetch_c "${examples}/fetch.c")
target_link_libraries(fetch_c PRIVATE libsocial::libsocial)
add_executable(fetch_cpp "${examples}/fetch.cpp")
target_link_libraries(fetch_cpp PRIVATE libsocial::libsocial)
