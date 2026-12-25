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

	/* The name or ID of the group that the post is in, if it is in one. */
	std::string	group;

	/* Of the post or of a photo in it: digits, or "pfbid...". */
	std::string	id;

	/* The link says that it is a video's, and "id" is the video's. */
	bool		video = false;

	/*
	 * The path of a link that the share button made. It has only a code,
	 * which Facebook redirects; all else is empty then.
	 */
	std::string	share;

	/* The code of a link to fb.watch, a video's; all else is empty then. */
	std::string	watch;

	/* Whether it says enough to be a permalink. */
	bool located(void) const { return !owner.empty() || !group.empty(); }

	/* The address of the post on www.facebook.com. */
	std::string address(void) const;
};

/*
 * False when it is not a link to a post, a photo or a video. Of a shared
 * link that is not known: it may lead to a profile.
 */
bool parse_facebook_link(const url &u, facebook_link *out);

/* The user name in the address of a profile; empty when it has none. */
std::string facebook_username(const url &u);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__PLATFORM__FACEBOOK__LINK__HPP */
