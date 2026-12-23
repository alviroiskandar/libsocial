# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
#
# What "cmake --install" puts where: the library, its headers, and what
# pkg-config and CMake need to find them.

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(libsocial_cmake_dir "${CMAKE_INSTALL_LIBDIR}/cmake/libsocial")

install(TARGETS libsocial EXPORT libsocial
	LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
	INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(DIRECTORY include/libsocial "${PROJECT_BINARY_DIR}/include/libsocial"
	DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
	FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp")

install(DIRECTORY man/ DESTINATION "${CMAKE_INSTALL_MANDIR}/man3"
	FILES_MATCHING PATTERN "*.3")

# The library contains simdjson, whose licenses ask for their notices to go
# with it.
install(FILES COPYING COPYING.simdjson DESTINATION "${CMAKE_INSTALL_DOCDIR}")

install(EXPORT libsocial
	FILE libsocialTargets.cmake
	NAMESPACE libsocial::
	DESTINATION "${libsocial_cmake_dir}")
configure_package_config_file(cmake/libsocialConfig.cmake.in
	"${PROJECT_BINARY_DIR}/libsocialConfig.cmake"
	INSTALL_DESTINATION "${libsocial_cmake_dir}")
# Until 1.0 a minor version may change the API.
write_basic_package_version_file(
	"${PROJECT_BINARY_DIR}/libsocialConfigVersion.cmake"
	COMPATIBILITY SameMinorVersion)
install(FILES
	"${PROJECT_BINARY_DIR}/libsocialConfig.cmake"
	"${PROJECT_BINARY_DIR}/libsocialConfigVersion.cmake"
	DESTINATION "${libsocial_cmake_dir}")

# The .pc file finds the prefix from its own place, so that an installed
# tree can be moved and "cmake --install --prefix" can change it.
file(RELATIVE_PATH libsocial_pc_prefix
	"${CMAKE_INSTALL_FULL_LIBDIR}/pkgconfig" "${CMAKE_INSTALL_PREFIX}")
configure_file(cmake/libsocial.pc.in "${PROJECT_BINARY_DIR}/libsocial.pc"
	@ONLY)
install(FILES "${PROJECT_BINARY_DIR}/libsocial.pc"
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig")
