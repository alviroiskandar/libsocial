# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
#
# The HTTP client made with crnet, which has to be installed: building it
# takes Chromium's sources (docs/development.md, The crnet client).

set(libsocial_crnet_oldest 0.35.0)

# crnet's package takes only its own minor version for the one asked for,
# so that the version is compared here.
find_package(crnet CONFIG QUIET)
if (NOT crnet_FOUND)
	message(FATAL_ERROR
		"LIBSOCIAL_CRNET needs crnet, at least "
		"${libsocial_crnet_oldest}, which was not found. Build and "
		"install it (https://github.com/ammarfaizi2/crnet, branch "
		"dev), and name its prefix with CMAKE_PREFIX_PATH.")
endif()
if (crnet_VERSION VERSION_LESS libsocial_crnet_oldest)
	message(FATAL_ERROR
		"LIBSOCIAL_CRNET needs crnet, at least "
		"${libsocial_crnet_oldest}; ${crnet_DIR} has "
		"${crnet_VERSION}.")
endif()
message(STATUS "Found crnet: ${crnet_DIR} (version ${crnet_VERSION})")

get_target_property(libsocial_crnet_include crnet::crnet
	INTERFACE_INCLUDE_DIRECTORIES)
get_target_property(libsocial_crnet_soname crnet::crnet IMPORTED_SONAME)
get_target_property(libsocial_crnet_dir crnet::crnet IMPORTED_LOCATION)
get_filename_component(libsocial_crnet_dir "${libsocial_crnet_dir}" DIRECTORY)

# Loaded and not linked, for the reason that crnet_client.cpp gives.
target_sources(libsocial_objects PRIVATE src/libsocial/http/crnet_client.cpp)
target_include_directories(libsocial_objects SYSTEM PRIVATE
	"${libsocial_crnet_include}")
target_compile_definitions(libsocial_objects PRIVATE LIBSOCIAL_CRNET
	LIBSOCIAL_CRNET_SONAME="${libsocial_crnet_soname}")
target_link_libraries(libsocial_objects PUBLIC ${CMAKE_DL_LIBS})
target_link_libraries(libsocial PRIVATE ${CMAKE_DL_LIBS})

# Where it is looked for: beside an installed libsocial.so, where it was at
# the time of the build, and where the system looks for libraries.
set(libsocial_crnet_rpath "$ORIGIN")
if (NOT libsocial_crnet_dir IN_LIST CMAKE_CXX_IMPLICIT_LINK_DIRECTORIES)
	list(APPEND libsocial_crnet_rpath "${libsocial_crnet_dir}")
endif()
set_target_properties(libsocial PROPERTIES
	BUILD_RPATH "${libsocial_crnet_dir}"
	INSTALL_RPATH "${libsocial_crnet_rpath}")
# The tests have the library's objects in them.
set(CMAKE_BUILD_RPATH "${libsocial_crnet_dir}")
