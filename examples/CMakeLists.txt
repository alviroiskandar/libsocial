# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>

add_executable(fetch_c fetch.c)
add_executable(fetch_cpp fetch.cpp)
target_link_libraries(fetch_c PRIVATE libsocial::libsocial libsocial_flags)
target_link_libraries(fetch_cpp PRIVATE libsocial::libsocial libsocial_flags)
