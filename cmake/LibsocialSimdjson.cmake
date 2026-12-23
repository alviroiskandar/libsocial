# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
#
# The target libsocial_simdjson: simdjson's single-file release, compiled
# into the library. Its two files are looked for in LIBSOCIAL_SIMDJSON_DIR
# and downloaded to it when they are missing. Either way they have to be
# the ones named here by their SHA-256 sums.

set(libsocial_simdjson_version 4.6.9)
set(libsocial_simdjson_sha256_simdjson.h
	0043db870ceb4c19756519ce9b8b8277ca1585d6222c39b9c022271b69884c4b)
set(libsocial_simdjson_sha256_simdjson.cpp
	452f682d543d3476808b25b8d8df8d884f7b7f4b2fb5df51e5123fd03f1c5e00)

set(LIBSOCIAL_SIMDJSON_DIR "${PROJECT_BINARY_DIR}/simdjson" CACHE PATH
    "Directory of simdjson.h and simdjson.cpp ${libsocial_simdjson_version}")

file(MAKE_DIRECTORY "${LIBSOCIAL_SIMDJSON_DIR}")
# Builds that run side by side may share the directory.
file(LOCK "${LIBSOCIAL_SIMDJSON_DIR}" DIRECTORY GUARD FILE TIMEOUT 300)
foreach (name simdjson.h simdjson.cpp)
	set(path "${LIBSOCIAL_SIMDJSON_DIR}/${name}")
	set(want "${libsocial_simdjson_sha256_${name}}")
	set(have "")
	if (EXISTS "${path}")
		file(SHA256 "${path}" have)
	endif()
	if (NOT have STREQUAL want)
		message(STATUS "Downloading ${name} "
			"${libsocial_simdjson_version}")
		file(DOWNLOAD
			"https://github.com/simdjson/simdjson/releases/download/v${libsocial_simdjson_version}/${name}"
			"${path}.part" STATUS status TLS_VERIFY ON)
		file(SHA256 "${path}.part" have)
		if (NOT have STREQUAL want)
			file(REMOVE "${path}.part")
			message(FATAL_ERROR
				"Could not download ${name}: ${status}, "
				"SHA-256 ${have} instead of ${want}. "
				"Without a network, set LIBSOCIAL_SIMDJSON_DIR "
				"to a directory that has the file.")
		endif()
		file(RENAME "${path}.part" "${path}")
	endif()
endforeach()
file(LOCK "${LIBSOCIAL_SIMDJSON_DIR}" DIRECTORY RELEASE)

add_library(libsocial_simdjson OBJECT
	"${LIBSOCIAL_SIMDJSON_DIR}/simdjson.cpp")
# SYSTEM: its warnings are not ours to repair.
target_include_directories(libsocial_simdjson SYSTEM PUBLIC
	"${LIBSOCIAL_SIMDJSON_DIR}")
set_target_properties(libsocial_simdjson PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN ON)
