// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The media objects that Instagram's and Threads' pages have in common.
 */
#ifndef LIBSOCIAL__PLATFORM__META__MEDIA__HPP
#define LIBSOCIAL__PLATFORM__META__MEDIA__HPP

#include <libsocial/libsocial.hpp>
#include <libsocial/util/json.hpp>
#include <libsocial/util/url.hpp>

namespace libsocial {

/* The values of "media_type". */
constexpr std::int64_t kMetaPhoto = 1;
constexpr std::int64_t kMetaVideo = 2;
constexpr std::int64_t kMetaSeveral = 8;

/*
 * Adds the photo or the video of an object, or each of the several that
 * it holds. What cannot be read makes the post incomplete.
 */
void add_meta_media(const json_object &o, bool largest_video, post *out);

/* Shortcodes: letters, digits, "-" and "_". */
bool is_meta_shortcode(const std::string &s);

/* Whether it is one of the servers of their photos and videos. */
bool is_meta_media_host(const url &u);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__PLATFORM__META__MEDIA__HPP */
