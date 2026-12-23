// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/file_type.hpp>

#include <gtest/gtest.h>

#include <string>

static std::string type(std::string_view start)
{
	const libsocial::file_type *t = libsocial::detect_file_type(start);

	return t ? t->extension : "unknown";
}

TEST(file_type, knows_photos_and_videos)
{
	using namespace std::string_view_literals;

	EXPECT_EQ(type("\xff\xd8\xff\xe0\0\x10JFIF"sv), "jpg");
	EXPECT_EQ(type("\x89PNG\r\n\x1a\n\0\0"sv), "png");
	EXPECT_EQ(type("GIF89a.."sv), "gif");
	EXPECT_EQ(type("RIFF\1\2\3\4WEBPVP8 "sv), "webp");
	EXPECT_EQ(type("\0\0\0\x18""ftypheic\0\0\0\0"sv), "heic");
	EXPECT_EQ(type("\0\0\0\x18""ftypmif1\0\0\0\0"sv), "heic");
	EXPECT_EQ(type("\0\0\0\x18""ftypavif\0\0\0\0"sv), "avif");
	EXPECT_EQ(type("\0\0\0\x18""ftypisom\0\0\0\0"sv), "mp4");
	EXPECT_EQ(type("\0\0\0\x18""ftypmp42\0\0\0\0"sv), "mp4");
	EXPECT_EQ(type("\x1a\x45\xdf\xa3\1\2"sv), "webm");
}

TEST(file_type, knows_what_it_does_not_know)
{
	using namespace std::string_view_literals;

	EXPECT_EQ(type(""), "unknown");
	EXPECT_EQ(type("\xff\xd8"), "unknown");
	EXPECT_EQ(type("<!DOCTYPE html>"), "unknown");
	EXPECT_EQ(type("RIFF\1\2\3\4WAVE"), "unknown");
	EXPECT_EQ(type("RIFF\1\2\3\4WEB"), "unknown");
	EXPECT_EQ(type("\0\0\0\x18""ftypqt  "sv), "unknown");
	EXPECT_EQ(type("\0\0\0\x18""ftyp"sv), "unknown");
}
