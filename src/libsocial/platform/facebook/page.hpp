// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Reading Facebook's pages (docs/platforms/facebook.md, Pages).
 */
#ifndef LIBSOCIAL__PLATFORM__FACEBOOK__PAGE__HPP
#define LIBSOCIAL__PLATFORM__FACEBOOK__PAGE__HPP

#include <libsocial/libsocial.hpp>
#include <libsocial/platform/facebook/link.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace libsocial {

/* What the page for embedding a post says of it. */
struct facebook_embed {
	facebook_link	permalink;
	std::int64_t	created_at = 0;
};

/* False when the page shows no post. */
bool read_facebook_embed(std::string_view page, facebook_embed *out);

/*
 * Finds the ID of the video that the page for embedding a video shows.
 * Without one it is unavailable.
 */
error read_facebook_video_embed(std::string_view page, std::string *id);

/*
 * The photos of a post with several. The post's page lists the first five
 * and says how many there are.
 */
struct facebook_album {
	std::string			set;	/* the name of its page */
	std::int64_t			count = 0;
	std::vector<std::string>	listed;	/* IDs */

	bool cut(void) const
	{
		return count > static_cast<std::int64_t>(listed.size());
	}
};

/*
 * Reads the page of a permalink. A page without the post's data gives an
 * incomplete post, from the tags of the link preview. If an album is cut,
 * that of the post or of the one that it shares, the post does not say so
 * yet. A video can come without an address.
 */
error read_facebook_page(std::string_view page, bool largest_video, post *out,
			 facebook_album *album, facebook_album *shared_album);

/*
 * Adds the photos that only the album's own page lists, as far as that
 * page, which may be empty, has them, and says how many are missing.
 */
void add_facebook_album(std::string_view page, const facebook_album &album,
			post *out);

/*
 * Whether the page of a permalink is that of a video, which has another
 * form, and the ID of the video.
 */
bool is_facebook_video_page(std::string_view page, std::string *id);

/* Reads the page "/reel/<id>", which Facebook has for every video. */
error read_facebook_video(std::string_view page, const std::string &id,
			  bool largest_video, post *out);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__PLATFORM__FACEBOOK__PAGE__HPP */
