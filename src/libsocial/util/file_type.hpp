// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * What kind of file some bytes begin. Neither the extension in a URL nor
 * the Content-Type is asked: platforms get both wrong.
 */
#ifndef LIBSOCIAL__UTIL__FILE_TYPE__HPP
#define LIBSOCIAL__UTIL__FILE_TYPE__HPP

#include <cstddef>
#include <string_view>

namespace libsocial {

struct file_type {
	const char	*extension;	/* without a dot */
	const char	*mime_type;
	bool		sound = false;	/* and nothing to see */
};

/* As many bytes are enough for every type. */
constexpr std::size_t kFileTypeBytes = 64;

/* nullptr when it is none of the types known here. */
const file_type *detect_file_type(std::string_view start);

/*
 * The type of a file that is known to hold sound alone. MP4 and WebM files
 * begin in the same way with a picture and without.
 */
const file_type *sound_type(const file_type *t);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__UTIL__FILE_TYPE__HPP */
