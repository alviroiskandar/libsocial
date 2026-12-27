# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
#
# The HTTP client made with Asio, which the option LIBSOCIAL_ASIO adds to
# the library (docs/design/04-http.md, The Asio backend).
#
# Asio is only headers. They are taken from LIBSOCIAL_ASIO_DIR if that has
# them, such as /usr/include with the package of a distribution. Otherwise
# the archive of the release named here is looked for in it, downloaded to
# it when it is missing, and checked against its SHA-256 sum.

set(libsocial_asio_version 1.40.0)
set(libsocial_asio_archive asio-1-40-0.tar.gz)
set(libsocial_asio_sha256
	804a4650416f63be74d429ce1ce72d39df9409ed8af4ab23346193561ff5bb97)

# The oldest that it is tested with, as asio/version.hpp writes it.
set(libsocial_asio_oldest 101801)

set(LIBSOCIAL_ASIO_DIR "${PROJECT_BINARY_DIR}/asio" CACHE PATH
    "Directory of asio.hpp, or of ${libsocial_asio_archive}")

find_package(Threads REQUIRED)
find_package(OpenSSL 3.0 QUIET)
find_package(ZLIB QUIET)
if (NOT OPENSSL_FOUND OR NOT ZLIB_FOUND)
	message(FATAL_ERROR
		"LIBSOCIAL_ASIO needs OpenSSL, at least 3.0, and zlib, both "
		"with their headers. On Debian and Ubuntu, install libssl-dev "
		"and zlib1g-dev; for copies elsewhere, set OPENSSL_ROOT_DIR "
		"and ZLIB_ROOT.")
endif()

if (EXISTS "${LIBSOCIAL_ASIO_DIR}/asio.hpp")
	set(libsocial_asio_include "${LIBSOCIAL_ASIO_DIR}")
else()
	set(path "${LIBSOCIAL_ASIO_DIR}/${libsocial_asio_archive}")
	file(MAKE_DIRECTORY "${LIBSOCIAL_ASIO_DIR}")
	# Builds that run side by side may share the directory.
	file(LOCK "${LIBSOCIAL_ASIO_DIR}" DIRECTORY GUARD FILE TIMEOUT 300)
	set(have "")
	if (EXISTS "${path}")
		file(SHA256 "${path}" have)
	endif()
	if (NOT have STREQUAL libsocial_asio_sha256)
		message(STATUS "Downloading Asio ${libsocial_asio_version}")
		file(DOWNLOAD
			"https://github.com/chriskohlhoff/asio/archive/refs/tags/${libsocial_asio_archive}"
			"${path}.part" STATUS status TLS_VERIFY ON)
		file(SHA256 "${path}.part" have)
		if (NOT have STREQUAL libsocial_asio_sha256)
			file(REMOVE "${path}.part")
			message(FATAL_ERROR
				"Could not download ${libsocial_asio_archive}: "
				"${status}, SHA-256 ${have} instead of "
				"${libsocial_asio_sha256}. Without a network, "
				"set LIBSOCIAL_ASIO_DIR to a directory that has "
				"the file, or to one that has asio.hpp, such as "
				"/usr/include with the package libasio-dev.")
		endif()
		file(RENAME "${path}.part" "${path}")
	endif()
	file(LOCK "${LIBSOCIAL_ASIO_DIR}" DIRECTORY RELEASE)

	# Renamed when it is whole, so that it is whole when it is there.
	set(tree "${PROJECT_BINARY_DIR}/asio-${libsocial_asio_version}")
	if (NOT EXISTS "${tree}")
		file(REMOVE_RECURSE "${tree}.part")
		file(ARCHIVE_EXTRACT INPUT "${path}"
			DESTINATION "${tree}.part" PATTERNS "*/include/*")
		file(RENAME "${tree}.part" "${tree}")
	endif()
	file(GLOB libsocial_asio_include "${tree}/*/include")
endif()

set(have "")
if (EXISTS "${libsocial_asio_include}/asio/version.hpp")
	file(STRINGS "${libsocial_asio_include}/asio/version.hpp" have
		REGEX "^#define ASIO_VERSION [0-9]+")
	string(REGEX REPLACE "^#define ASIO_VERSION ([0-9]+).*" "\\1"
		have "${have}")
endif()
if (have STREQUAL "" OR have LESS libsocial_asio_oldest)
	message(FATAL_ERROR
		"${LIBSOCIAL_ASIO_DIR} has no Asio of version 1.18.1 or later.")
endif()

target_sources(libsocial_objects PRIVATE
	src/libsocial/http/asio_answer.cpp
	src/libsocial/http/asio_client.cpp
	src/libsocial/http/asio_proxy.cpp)
# SYSTEM: its warnings are not ours to repair.
target_include_directories(libsocial_objects SYSTEM PRIVATE
	"${libsocial_asio_include}")
# Asio makes its symbols visible unless it is told not to. A program with
# another version of it would mix up the two.
target_compile_definitions(libsocial_objects PRIVATE
	LIBSOCIAL_ASIO
	ASIO_STANDALONE
	ASIO_NO_DEPRECATED
	ASIO_DISABLE_VISIBILITY)
set(libsocial_asio_libraries OpenSSL::SSL OpenSSL::Crypto ZLIB::ZLIB
	Threads::Threads)
target_link_libraries(libsocial_objects PRIVATE ${libsocial_asio_libraries})
target_link_libraries(libsocial PRIVATE ${libsocial_asio_libraries})

# A thread that looks up a name may outlive the call that started it
# (docs/design/02-architecture.md, Threads), so its code has to stay when a
# program closes the library with dlclose().
if (NOT APPLE)
	target_link_options(libsocial PRIVATE -Wl,-z,nodelete)
endif()
