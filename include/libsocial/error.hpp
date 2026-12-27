// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * What a call of the library can fail with.
 */
#ifndef LIBSOCIAL__ERROR__HPP
#define LIBSOCIAL__ERROR__HPP

#include <libsocial/export.h>

#include <chrono>
#include <string>
#include <utility>

namespace libsocial {

/*
 * Told apart by what a program can do about them (docs/design.md
 * section 3, Errors). The C API has the same numbers, which never change.
 */
enum class errc {
	ok = 0,

	invalid_argument = 1,	/* the call makes no sense */
	invalid_url = 2,	/* not an http or https URL */
	unsupported_url = 3,	/* not a link to a post known here */

	/* What the platform says. */
	login_required = 4,	/* it asks for a login, perhaps for a while */
	unavailable = 5,	/* no such post, or not for everyone */
	layout_changed = 6,	/* libsocial does not understand the page */
	rate_limited = 7,	/* it asks to slow down */
	http_status = 8,	/* another status than expected */

	/* The connection. */
	refused_host = 9,	/* leads away from the platform */
	network_failed = 10,	/* no connection, or it broke */
	tls_failed = 11,	/* no secure connection to the right server */
	timed_out = 12,
	too_large = 13,		/* over a limit of client_options */

	/* Saving. */
	already_exists = 14,	/* a file is in the way */
	io_failed = 15,

	out_of_memory = 16,	/* from the C API only */
	internal = 17,		/* a bug in libsocial */

	/* Another program, such as yt-dlp. */
	program_missing = 18,	/* it cannot be started */
	program_failed = 19,	/* it did not do what it was started for */
};

/* "login_required" for errc::login_required. */
LIBSOCIAL_API const char *errc_name(errc c) noexcept;

/* What the code means, in a few words. */
LIBSOCIAL_API const char *errc_description(errc c) noexcept;

class error {
public:
	/* No error. */
	error(void) = default;

	/* The message is for people; it says what happened to what. */
	error(errc c, std::string message,
	      std::chrono::seconds retry_after = std::chrono::seconds(0)):
		code_(c), message_(std::move(message)),
		retry_after_(retry_after)
	{
	}

	/* True when something failed. */
	explicit operator bool(void) const noexcept
	{
		return code_ != errc::ok;
	}

	errc code(void) const noexcept { return code_; }
	const std::string &message(void) const noexcept { return message_; }

	/*
	 * How long the platform asks to wait before the next request to it;
	 * 0 when it does not say. Mostly with errc::rate_limited.
	 */
	std::chrono::seconds retry_after(void) const noexcept
	{
		return retry_after_;
	}

private:
	errc			code_ = errc::ok;
	std::string		message_;
	std::chrono::seconds	retry_after_{0};
};

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__ERROR__HPP */
