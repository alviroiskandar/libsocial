// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Joins a file with a picture and one with the sound to it into one, as
 * platforms have them for streaming: MP4 files in fragments, one track
 * each. Nothing is encoded again. The result is an ordinary MP4 file with
 * one index at its beginning, which more players open than fragments.
 */
#ifndef LIBSOCIAL__MEDIA__MP4_JOIN__HPP
#define LIBSOCIAL__MEDIA__MP4_JOIN__HPP

#include <libsocial/http.hpp>

#include <string>

namespace libsocial {

/*
 * Reads two files and writes the joined one to the sink. A file that is
 * not built as expected is an error, never a guess: layout_changed.
 */
error join_mp4(const std::string &picture, const std::string &sound,
	       http_sink &out);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__MEDIA__MP4_JOIN__HPP */
