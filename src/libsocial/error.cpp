// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/error.hpp>

namespace libsocial {

static const struct {
	errc		code;
	const char	*name;
	const char	*description;
} kErrors[] = {
	{ errc::ok, "ok", "no error" },
	{ errc::invalid_argument, "invalid_argument", "invalid argument" },
	{ errc::invalid_url, "invalid_url", "not an http or https URL" },
	{ errc::unsupported_url, "unsupported_url",
	  "not a link to a post of a supported platform" },
	{ errc::login_required, "login_required",
	  "the platform asks for a login" },
	{ errc::unavailable, "unavailable",
	  "the post does not exist or is not public" },
	{ errc::layout_changed, "layout_changed",
	  "the platform's page is not as expected" },
	{ errc::rate_limited, "rate_limited", "too many requests" },
	{ errc::http_status, "http_status", "unexpected HTTP status" },
	{ errc::refused_host, "refused_host",
	  "the address leads away from the platform" },
	{ errc::network_failed, "network_failed", "network failure" },
	{ errc::tls_failed, "tls_failed", "no secure connection" },
	{ errc::timed_out, "timed_out", "timed out" },
	{ errc::too_large, "too_large", "larger than allowed" },
	{ errc::already_exists, "already_exists", "the file exists already" },
	{ errc::io_failed, "io_failed", "input/output error" },
	{ errc::out_of_memory, "out_of_memory", "out of memory" },
	{ errc::internal, "internal", "internal error" },
	{ errc::program_missing, "program_missing",
	  "another program that is needed cannot be started" },
	{ errc::program_failed, "program_failed", "another program failed" },
};

const char *errc_name(errc c) noexcept
{
	for (const auto &e : kErrors) {
		if (e.code == c)
			return e.name;
	}
	return "unknown";
}

const char *errc_description(errc c) noexcept
{
	for (const auto &e : kErrors) {
		if (e.code == c)
			return e.description;
	}
	return "unknown error";
}

} /* namespace libsocial */
