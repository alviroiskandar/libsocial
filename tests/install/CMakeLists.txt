# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
#
# A project of its own that uses an installed libsocial, for
# scripts/check-install.sh.

cmake_minimum_required(VERSION 3.22)
project(libsocial_install_test LANGUAGES C CXX)

find_package(libsocial 0.1 REQUIRED CONFIG)

add_executable(version version.c)
target_link_libraries(version PRIVATE libsocial::libsocial)
