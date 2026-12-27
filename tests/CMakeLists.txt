# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>

find_package(GTest REQUIRED)

# libsocial_add_test(<name> LABEL <unit|network|live> SOURCES <file>...)
#
# The label says what a test needs: nothing, the loopback interface, or
# the platforms (docs/design/08-development.md, Tests).
function(libsocial_add_test name)
	cmake_parse_arguments(ARG "" "LABEL" "SOURCES" ${ARGN})
	add_executable(${name} ${ARG_SOURCES})
	target_link_libraries(${name} PRIVATE
		libsocial_objects libsocial_simdjson libsocial_flags
		GTest::gtest_main)
	target_compile_definitions(${name} PRIVATE
		LIBSOCIAL_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
		LIBSOCIAL_FAKE_YTDLP="${CMAKE_CURRENT_SOURCE_DIR}/support/fake-yt-dlp")
	add_test(NAME ${name} COMMAND ${name})
	set_tests_properties(${name} PROPERTIES
		LABELS ${ARG_LABEL} TIMEOUT 60)
endfunction()

libsocial_add_test(test_version LABEL unit SOURCES unit/test_version.cpp)
libsocial_add_test(test_url LABEL unit SOURCES unit/test_url.cpp)
libsocial_add_test(test_html LABEL unit SOURCES unit/test_html.cpp)
libsocial_add_test(test_json LABEL unit SOURCES unit/test_json.cpp)
libsocial_add_test(test_time LABEL unit SOURCES unit/test_time.cpp)
libsocial_add_test(test_file_type LABEL unit SOURCES unit/test_file_type.cpp)
libsocial_add_test(test_fetcher LABEL unit SOURCES unit/test_fetcher.cpp)
libsocial_add_test(test_http_backends LABEL network SOURCES network/test_http_backends.cpp)
libsocial_add_test(test_client LABEL unit SOURCES unit/test_client.cpp)
libsocial_add_test(test_facebook LABEL unit SOURCES unit/test_facebook.cpp)
libsocial_add_test(test_save LABEL unit SOURCES unit/test_save.cpp)
libsocial_add_test(test_instagram LABEL unit SOURCES unit/test_instagram.cpp)
libsocial_add_test(test_threads LABEL unit SOURCES unit/test_threads.cpp)
libsocial_add_test(test_capi LABEL unit SOURCES unit/test_capi.cpp unit/test_capi.c)

# Skipped without LIBSOCIAL_LIVE_POSTS (docs/development.md, Live tests).
libsocial_add_test(test_live LABEL live SOURCES live/test_live.cpp)
set_tests_properties(test_live PROPERTIES TIMEOUT 600)
libsocial_add_test(test_x LABEL unit SOURCES unit/test_x.cpp)
libsocial_add_test(test_mp4_join LABEL unit SOURCES unit/test_mp4_join.cpp)
libsocial_add_test(test_dash LABEL unit SOURCES unit/test_dash.cpp)

if (LIBSOCIAL_ASIO)
	libsocial_add_test(test_asio_answer LABEL unit SOURCES unit/test_asio_answer.cpp)
	libsocial_add_test(test_asio_proxy LABEL unit SOURCES unit/test_asio_proxy.cpp)
	libsocial_add_test(test_asio_client LABEL network SOURCES network/test_asio_client.cpp)
	target_link_libraries(test_asio_client PRIVATE ${CMAKE_DL_LIBS})
endif()

if (LIBSOCIAL_YTDLP)
	libsocial_add_test(test_process LABEL unit SOURCES unit/test_process.cpp)
	libsocial_add_test(test_ytdlp LABEL unit SOURCES unit/test_ytdlp.cpp)
	libsocial_add_test(test_youtube LABEL unit SOURCES unit/test_youtube.cpp)

	# Skipped without a yt-dlp (docs/development.md, Tests). It takes
	# seconds to start, so that its tests run side by side.
	libsocial_add_test(test_real_ytdlp LABEL network SOURCES network/test_real_ytdlp.cpp)
	set_tests_properties(test_real_ytdlp PROPERTIES
		ENVIRONMENT GTEST_FILTER=*.describes_and_downloads_a_video)
	foreach (name names_picture_and_sound_apart says_why_it_fails)
		add_test(NAME test_real_ytdlp_${name} COMMAND test_real_ytdlp)
		set_tests_properties(test_real_ytdlp_${name} PROPERTIES
			LABELS network TIMEOUT 60
			ENVIRONMENT GTEST_FILTER=*.${name})
	endforeach()
endif()

if (LIBSOCIAL_CRNET)
	libsocial_add_test(test_crnet_client LABEL network SOURCES network/test_crnet_client.cpp)
	target_compile_definitions(test_crnet_client PRIVATE
		LIBSOCIAL_CRNET_SONAME="${libsocial_crnet_soname}")

	# As a program has it: linked to libsocial.so and nothing else.
	add_executable(test_crnet_program network/test_crnet_program.cpp)
	target_link_libraries(test_crnet_program PRIVATE
		libsocial libsocial_flags)
	add_test(NAME test_crnet_program COMMAND test_crnet_program)
	set_tests_properties(test_crnet_program PROPERTIES
		LABELS network TIMEOUT 60)

	# AddressSanitizer has a dlopen() of its own, which does not look
	# where the caller's file says.
	if (LIBSOCIAL_ASAN)
		set_tests_properties(
			test_http_backends test_crnet_client test_crnet_program
			PROPERTIES ENVIRONMENT
			"LD_LIBRARY_PATH=${libsocial_crnet_dir}")
	endif()
endif()
