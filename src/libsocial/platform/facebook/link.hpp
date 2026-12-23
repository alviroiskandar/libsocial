// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The forms of Facebook's links (docs/platforms/facebook.md, Links).
 */
#ifndef LIBSOCIAL__PLATFORM__FACEBOOK__LINK__HPP
#define LIBSOCIAL__PLATFORM__FACEBOOK__LINK__HPP

#include <libsocial/util/url.hpp>

#include <string>

namespace libsocial {

struct facebook_link {
	/* A user name or numeric ID; empty when the link has none. */
	std::string	owner;

	/* Of the post or of a photo in it: digits, or "pfbid...". */
	std::string	id;

	/* The link says that it is a video's, and "id" is the video's. */
	bool		video = false;
};

/* False when it is not a link to a post, a photo or a video. */
bool parse_facebook_link(const url &u, facebook_link *out);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__PLATFORM__FACEBOOK__LINK__HPP */
