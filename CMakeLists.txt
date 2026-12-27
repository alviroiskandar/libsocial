# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>

cmake_minimum_required(VERSION 3.22)

# CMake writes a file "Makefile" where it builds. In the source tree that
# would overwrite the project's own.
if (CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
	message(FATAL_ERROR
		"Build outside the source tree: cmake -S . -B build\n"
		"(Delete the CMakeCache.txt and CMakeFiles/ this attempt left.)")
endif()

project(libsocial
	VERSION 0.2.0
	DESCRIPTION "Download the content of social media posts"
	LANGUAGES C CXX)

# Changes with every release that breaks programs built before
# (docs/design/03-api.md, Versions and the ABI).
set(LIBSOCIAL_SOVERSION 1)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

# Off when another project includes this one.
if (CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
	set(libsocial_top_level ON)
else()
	set(libsocial_top_level OFF)
endif()

option(LIBSOCIAL_BUILD_TESTS "Build the tests" ${libsocial_top_level})
option(LIBSOCIAL_BUILD_EXAMPLES "Build the examples" ${libsocial_top_level})
option(LIBSOCIAL_YTDLP "Support platforms that need the program yt-dlp" ON)
option(LIBSOCIAL_ASIO "Build the HTTP client made with Asio" OFF)
option(LIBSOCIAL_WERROR "Treat warnings as errors" OFF)
option(LIBSOCIAL_ASAN "Build with AddressSanitizer" OFF)
option(LIBSOCIAL_UBSAN "Build with UndefinedBehaviorSanitizer" OFF)
option(LIBSOCIAL_CRNET "Add the HTTP client made with crnet" OFF)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(LibsocialFlags)
include(LibsocialSimdjson)

find_package(CURL REQUIRED)

configure_file(include/libsocial/version.h.in
	       "${PROJECT_BINARY_DIR}/include/libsocial/version.h" @ONLY)

# The library is made of these objects, and so are the tests: what is not
# exported is out of their reach in the shared library.
add_library(libsocial_objects OBJECT
	src/libsocial/capi.cpp
	src/libsocial/client.cpp
	src/libsocial/error.cpp
	src/libsocial/http/backends.cpp
	src/libsocial/http/curl_client.cpp
	src/libsocial/http/fetcher.cpp
	src/libsocial/media/mp4_join.cpp
	src/libsocial/platform/facebook/facebook.cpp
	src/libsocial/platform/facebook/link.cpp
	src/libsocial/platform/facebook/page.cpp
	src/libsocial/platform/instagram/instagram.cpp
	src/libsocial/platform/meta/dash.cpp
	src/libsocial/platform/meta/media.cpp
	src/libsocial/platform/registry.cpp
	src/libsocial/platform/threads/threads.cpp
	src/libsocial/platform/x/x.cpp
	src/libsocial/save.cpp
	src/libsocial/util/file_type.cpp
	src/libsocial/util/html.cpp
	src/libsocial/util/json.cpp
	src/libsocial/util/json_writer.cpp
	src/libsocial/util/time.cpp
	src/libsocial/util/url.cpp
	src/libsocial/version.cpp)
if (LIBSOCIAL_YTDLP)
	target_compile_definitions(libsocial_objects PUBLIC LIBSOCIAL_YTDLP)
	target_sources(libsocial_objects PRIVATE
		src/libsocial/platform/youtube/youtube.cpp
		src/libsocial/util/process.cpp
		src/libsocial/ytdlp/ytdlp.cpp)
else()
	target_sources(libsocial_objects PRIVATE
		src/libsocial/ytdlp/without.cpp)
endif()
target_include_directories(libsocial_objects PUBLIC
	"${PROJECT_SOURCE_DIR}/include"
	"${PROJECT_BINARY_DIR}/include"
	"${PROJECT_SOURCE_DIR}/src")
target_include_directories(libsocial_objects SYSTEM PUBLIC
	"${LIBSOCIAL_SIMDJSON_DIR}")
target_link_libraries(libsocial_objects
	PUBLIC CURL::libcurl
	PRIVATE libsocial_flags)
set_target_properties(libsocial_objects PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN ON)

# The target has the project's name; without OUTPUT_NAME the file would be
# liblibsocial.so.
add_library(libsocial SHARED
	$<TARGET_OBJECTS:libsocial_objects>
	$<TARGET_OBJECTS:libsocial_simdjson>)
add_library(libsocial::libsocial ALIAS libsocial)
target_include_directories(libsocial INTERFACE
	"$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
	"$<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include>")
target_link_libraries(libsocial PRIVATE libsocial_flags CURL::libcurl)
set_target_properties(libsocial PROPERTIES
	OUTPUT_NAME social
	VERSION ${PROJECT_VERSION}
	SOVERSION ${LIBSOCIAL_SOVERSION})

if (LIBSOCIAL_ASIO)
	include(LibsocialAsio)
endif()

if (LIBSOCIAL_CRNET)
	include(LibsocialCrnet)
endif()

include(LibsocialInstall)

if (LIBSOCIAL_BUILD_TESTS)
	enable_testing()
	add_subdirectory(tests)
endif()

if (LIBSOCIAL_BUILD_EXAMPLES)
	add_subdirectory(examples)
endif()
