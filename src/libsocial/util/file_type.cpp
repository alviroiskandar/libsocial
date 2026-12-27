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
static const file_type kMkv = { "mkv", "video/x-matroska" };
static const file_type kM4a = { "m4a", "audio/mp4", true };
static const file_type kMp3 = { "mp3", "audio/mpeg", true };
static const file_type kAac = { "aac", "audio/aac", true };
static const file_type kOpus = { "opus", "audio/ogg", true };
static const file_type kOgg = { "ogg", "audio/ogg", true };
static const file_type kFlac = { "flac", "audio/flac", true };
static const file_type kWav = { "wav", "audio/wav", true };

static const file_type kSoundWebm = { "webm", "audio/webm", true };
static const file_type kMka = { "mka", "audio/x-matroska", true };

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
	if (begins(start, "RIFF") && start.size() >= 12) {
		if (start.substr(8, 4) == "WEBP")
			return &kWebp;
		if (start.substr(8, 4) == "WAVE")
			return &kWav;
	}
	/* WebM is Matroska with fewer formats, and names itself. */
	if (begins(start, "\x1a\x45\xdf\xa3"))
		return start.find("matroska") == std::string_view::npos ?
			&kWebm : &kMkv;
	if (begins(start, "ID3") || begins(start, "\xff\xfb") ||
	    begins(start, "\xff\xf3") || begins(start, "\xff\xf2"))
		return &kMp3;
	if (begins(start, "\xff\xf1") || begins(start, "\xff\xf9"))
		return &kAac;
	if (begins(start, "OggS"))
		return start.find("OpusHead") == std::string_view::npos ?
			&kOgg : &kOpus;
	if (begins(start, "fLaC"))
		return &kFlac;

	/* ISO media files name their brand after "ftyp". */
	if (start.size() >= 12 && start.substr(4, 4) == "ftyp") {
		const std::string_view brand = start.substr(8, 4);

		if (begins(brand, "M4A"))
			return &kM4a;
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

const file_type *sound_type(const file_type *t)
{
	if (t == &kMp4)
		return &kM4a;
	if (t == &kWebm)
		return &kSoundWebm;
	return t == &kMkv ? &kMka : t;
}

} /* namespace libsocial */
