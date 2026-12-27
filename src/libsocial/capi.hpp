// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * What is behind the C API's opaque types, for capi.cpp and its test.
 */
#ifndef LIBSOCIAL__CAPI__HPP
#define LIBSOCIAL__CAPI__HPP

#include <libsocial/libsocial.h>
#include <libsocial/libsocial.hpp>

struct libsocial_client {
	libsocial::client_options		options;

	/* Made anew when an option has changed. */
	std::unique_ptr<libsocial::client>	client;

	/* Of the last failure. */
	libsocial::error			failure;

	std::string				ytdlp_version;
};

struct libsocial_ytdlp_result {
	libsocial::ytdlp_result	r;
};

struct libsocial_post {
	libsocial::post			p;

	/* A copy of p.shared. */
	std::unique_ptr<libsocial_post>	shared;
};

struct libsocial_files {
	std::vector<std::string>	paths;
};

#endif /* #ifndef LIBSOCIAL__CAPI__HPP */
