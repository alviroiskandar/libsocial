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
	std::chrono::milliseconds	request_interval{0};
};

/*
 * Asked before each request, those of redirects included. An error keeps
 * the request from being sent and becomes the result.
 */
using url_check = std::function<error(const url &)>;

/*
 * What answered. A failure with a status fills it as well: some platforms
 * say in the body what is wrong.
 */
struct page {
	url		address;	/* after redirects */
	http_response	answer;
	std::string	body;
};

/*
 * The seconds from now to a time that a server names, which is not beyond
 * reason: 0 when it is past or more than a week away.
 */
std::chrono::seconds time_until(std::int64_t unix_time);

/* Keeps requests apart. It lives as long as the client. */
class request_pacer {
public:
	/* Waits until "interval" has passed since the call before. */
	void wait(std::chrono::milliseconds interval);

private:
	std::chrono::steady_clock::time_point	last_;
	bool					used_ = false;
};

class fetcher {
public:
	/* Without a pacer, pages are asked for at once. */
	fetcher(http_client &http, const fetch_limits &limits,
		request_pacer *pacer = nullptr):
		http_(http), limits_(limits), pacer_(pacer)
	{
	}

	error get_page(const url &u, const std::vector<http_header> &headers,
		       const url_check &check, page *out);

	/* An answer to a POST that redirects is a failure. */
	error post_page(const url &u, const std::vector<http_header> &headers,
			const std::string &body, const url_check &check,
			page *out);

	/* Only the body of the last answer, after redirects, goes to it. */
	error download(const url &u, const std::vector<http_header> &headers,
		       const url_check &check, http_sink &body,
		       http_response *res);

private:
	error follow(url u, http_request req, const url_check &check,
		     std::uint64_t max_size, bool is_page, http_sink &body,
		     http_response *res, url *last);
	error request_page(const url &u, http_request req,
			   const url_check &check, page *out);

	http_client		&http_;
	const fetch_limits	limits_;
	request_pacer		*pacer_;
};

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__HTTP__FETCHER__HPP */
