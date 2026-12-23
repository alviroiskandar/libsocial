// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Absolute http and https URLs, parsed strictly: what two parsers could
 * read differently is refused rather than guessed at (docs/design.md
 * section 7, Untrusted input).
 */
#ifndef LIBSOCIAL__UTIL__URL__HPP
#define LIBSOCIAL__UTIL__URL__HPP

#include <string>
#include <string_view>
#include <vector>

namespace libsocial {

class url {
public:
	/*
	 * Refuses other schemes, user names, control characters, spaces,
	 * backslashes and hosts that are not plain names. The fragment is
	 * dropped, since servers never see it.
	 */
	static bool parse(std::string_view text, url *out);

	/* What a Location header or a link on this URL's page leads to. */
	bool resolve(std::string_view reference, url *out) const;

	const std::string &scheme(void) const { return scheme_; }
	const std::string &host(void) const { return host_; }
	const std::string &path(void) const { return path_; }
	const std::string &query(void) const { return query_; }

	/* 0 for the scheme's own port. */
	int port(void) const { return port_; }

	/* Whether the host is the domain or below it. */
	bool host_within(std::string_view domain) const;

	/* The parts of the path between slashes, decoded, no empty ones. */
	std::vector<std::string> segments(void) const;

	/* The first query parameter of that name, decoded. */
	bool parameter(std::string_view name, std::string *out) const;

	/*
	 * Removes a query parameter and leaves the others byte for byte,
	 * which signed URLs need.
	 */
	void remove_parameter(std::string_view name);

	/* Turns http into https. False when a port ties it to http. */
	bool upgrade(void);

	std::string str(void) const;

private:
	std::string	scheme_;
	std::string	host_;
	int		port_ = 0;
	std::string	path_;		/* starts with a slash */
	std::string	query_;		/* without the question mark */
};

/* Percent-encodes everything but letters, digits and "-._~". */
std::string url_encode(std::string_view text);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__UTIL__URL__HPP */
