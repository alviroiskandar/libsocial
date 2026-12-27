// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Which proxy the environment names, for the client made with Asio. The
 * variables mean what they mean to curl, so that a user sets them once
 * for every backend (docs/design.md section 4, The Asio backend).
 */
#ifndef LIBSOCIAL__HTTP__ASIO_PROXY__HPP
#define LIBSOCIAL__HTTP__ASIO_PROXY__HPP

#include <libsocial/error.hpp>
#include <libsocial/util/url.hpp>

#include <string>
#include <string_view>

namespace libsocial {

struct http_proxy {
	std::string	host;	/* empty for none */
	int		port = 0;

	/* The value of Proxy-Authorization; empty without a user. */
	std::string	authorization;
};

/*
 * The proxy for a request to that URL. One that is named but cannot be
 * used is an error: to go around it could show the user's address to a
 * server that must not see it.
 */
error proxy_from_environment(const url &u, http_proxy *out);

/* "[http://][user[:password]@]host[:port][/]", as in those variables. */
error parse_proxy(std::string_view text, http_proxy *out);

/* Whether a no_proxy variable excepts the host. */
bool is_excepted(std::string_view no_proxy, const std::string &host);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__HTTP__ASIO_PROXY__HPP */
