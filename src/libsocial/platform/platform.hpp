// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * What the library asks of a platform, and the table of those it has
 * (docs/design.md section 5, The module).
 */
#ifndef LIBSOCIAL__PLATFORM__PLATFORM__HPP
#define LIBSOCIAL__PLATFORM__PLATFORM__HPP

#include <libsocial/http/fetcher.hpp>
#include <libsocial/libsocial.hpp>
#include <libsocial/util/url.hpp>

#include <map>
#include <string>
#include <vector>

namespace libsocial {

/* What a module works with during a call. */
struct fetch_context {
	fetcher				&http;

	/* Sent with every request. */
	const std::vector<http_header>	&headers;

	/* client_options::largest_video */
	bool				largest_video;

	/* client_options::find_username */
	bool				find_username;

	/* Before a page is asked for again. */
	std::chrono::milliseconds	retry_delay;

	/*
	 * What the platform gave the client to show with its requests, if
	 * it does that. The client keeps it from call to call.
	 */
	std::string			&token;
};

/* Modules hold no state; one object of each serves all clients. */
class platform_module {
public:
	virtual ~platform_module(void);

	virtual platform_id id(void) const = 0;
	virtual const char *name(void) const = 0;

	/* Whether it is a link to a post, judged by the URL alone. */
	virtual bool takes(const url &link) const = 0;

	/*
	 * Fetches the post of a link that it takes. The caller fills
	 * post::platform and post::source_url.
	 */
	virtual error fetch(const fetch_context &ctx, const url &link,
			    post *out) const = 0;

	/* Asked before media are requested, redirects included. */
	virtual error check_media(const url &u) const = 0;

	/* What requests carry unless the program names itself. */
	virtual std::vector<http_header> headers(void) const;
};

/*
 * For a page that asks for a login. That is no proof that the post is not
 * public: an address that has asked for much may get such pages too.
 */
error login_wanted(const std::string &platform);

/* Marks a post incomplete and adds what it lacks to post::missing. */
void add_missing(post *p, const std::string &what);

/* The headers of a browser in which a person opens a link. */
std::vector<http_header> browser_headers(void);

using platform_table = std::vector<const platform_module *>;

const platform_table &all_platforms(void);

/* nullptr when none takes it. */
const platform_module *find_platform(const platform_table &table,
				     const url &link);
const platform_module *find_platform(const platform_table &table,
				     platform_id id);

/* What a client remembers of a platform from call to call. */
struct platform_state {
	std::string	token;		/* fetch_context::token */
	request_pacer	pacer;
};

using platform_states = std::map<platform_id, platform_state>;

/* client::fetch() with a table of its own, for tests. */
error fetch_post(const platform_table &table, http_client &http,
		 const client_options &options, const std::string &link,
		 post *out, platform_states *states = nullptr);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__PLATFORM__PLATFORM__HPP */
