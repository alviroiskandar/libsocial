// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Requests under the library's rules, whichever client sends them: https
 * only, to hosts that the caller agrees to, redirects included, and
 * within the limits of size and time.
 */
#ifndef LIBSOCIAL__HTTP__FETCHER__HPP
#define LIBSOCIAL__HTTP__FETCHER__HPP

#include <libsocial/http.hpp>
#include <libsocial/util/url.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace libsocial {

struct fetch_limits {
	std::chrono::milliseconds	connect_timeout{15000};
	std::chrono::milliseconds	page_timeout{30000};
	std::chrono::milliseconds	stall_timeout{30000};
	std::uint64_t			max_page_size = 16u << 20;
	std::uint64_t			max_media_size = 1u << 30;
};

/*
 * Asked before each request, those of redirects included. An error keeps
 * the request from being sent and becomes the result.
 */
using url_check = std::function<error(const url &)>;

struct page {
	url		address;	/* after redirects */
	std::string	body;
};

class fetcher {
public:
	fetcher(http_client &http, const fetch_limits &limits):
		http_(http), limits_(limits)
	{
	}

	error get_page(const url &u, const std::vector<http_header> &headers,
		       const url_check &check, page *out);

	/* Only the body of the last answer, after redirects, goes to it. */
	error download(const url &u, const std::vector<http_header> &headers,
		       const url_check &check, http_sink &body,
		       http_response *res);

private:
	error follow(url u, http_request req, const url_check &check,
		     std::uint64_t max_size, http_sink &body,
		     http_response *res, url *last);

	http_client		&http_;
	const fetch_limits	limits_;
};

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__HTTP__FETCHER__HPP */
