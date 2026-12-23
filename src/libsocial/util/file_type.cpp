// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/file_type.hpp>

namespace libsocial {

static const file_type kJpeg = { "jpg", "image/jpeg" };
static const file_type kPng = { "png", "image/png" };
static const file_type kGif = { "gif", "image/gif" };
static const file_type kWebp = { "webp", "image/webp" };
static const file_type kHeic = { "heic", "image/heic" };
static const file_type kAvif = { "avif", "image/avif" };
static const file_type kMp4 = { "mp4", "video/mp4" };
static const file_type kWebm = { "webm", "video/webm" };

static bool begins(std::string_view s, std::string_view with)
{
	return s.substr(0, with.size()) == with;
}

const file_type *detect_file_type(std::string_view start)
{
	if (begins(start, "\xff\xd8\xff"))
		return &kJpeg;
	if (begins(start, "\x89PNG\r\n\x1a\n"))
		return &kPng;
	if (begins(start, "GIF87a") || begins(start, "GIF89a"))
		return &kGif;
	if (begins(start, "RIFF") && start.size() >= 12 &&
	    start.substr(8, 4) == "WEBP")
		return &kWebp;
	if (begins(start, "\x1a\x45\xdf\xa3"))
		return &kWebm;

	/* ISO media files name their brand after "ftyp". */
	if (start.size() >= 12 && start.substr(4, 4) == "ftyp") {
		const std::string_view brand = start.substr(8, 4);

		if (brand == "avif" || brand == "avis")
			return &kAvif;
		if (begins(brand, "hei") || begins(brand, "hev") ||
		    brand == "mif1" || brand == "msf1")
			return &kHeic;
		if (begins(brand, "iso") || begins(brand, "mp4") ||
		    begins(brand, "avc") || brand == "dash" ||
		    begins(brand, "M4V"))
			return &kMp4;
	}
	return nullptr;
}

} /* namespace libsocial */
