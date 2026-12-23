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

#include <string_view>

namespace libsocial {

/* What the page for embedding a post says of it. */
struct facebook_embed {
	facebook_link	permalink;
	std::int64_t	created_at = 0;
};

/* False when the page shows no post. */
bool read_facebook_embed(std::string_view page, facebook_embed *out);

/*
 * Reads the page of a permalink. A page without the post's data gives an
 * incomplete post, from the tags of the link preview.
 */
error read_facebook_page(std::string_view page, post *out);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__PLATFORM__FACEBOOK__PAGE__HPP */
