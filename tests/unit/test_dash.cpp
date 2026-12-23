// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/platform/meta/dash.hpp>

#include <gtest/gtest.h>

using namespace libsocial;

static std::string version(const std::string &attributes,
			   const std::string &url)
{
	return "<Representation id=\"1\" " + attributes + "><BaseURL>" + url +
	       "</BaseURL><SegmentBase indexRange=\"1-2\"><Initialization "
	       "range=\"0-9\"/></SegmentBase></Representation>";
}

static std::string manifest(const std::string &versions)
{
	return "<?xml version=\"1.0\"?>\n<MPD xmlns=\"urn:mpeg:dash:schema:"
	       "mpd:2011\" type=\"static\"><Period><AdaptationSet>" +
	       versions + "</AdaptationSet></Period></MPD>";
}

static const std::string kCdn = "https://video.example.fbcdn.net/";
static const std::string kSound = version(
	"mimeType=\"audio/mp4\" codecs=\"mp4a.40.5\" bandwidth=\"60000\"",
	kCdn + "sound.mp4?a=1&amp;oh=s");

static std::string video(int width, int height, int bandwidth,
			 const std::string &name)
{
	return version("mimeType=\"video/mp4\" codecs=\"vp09\" width=\"" +
		       std::to_string(width) + "\" height=\"" +
		       std::to_string(height) + "\" bandwidth=\"" +
		       std::to_string(bandwidth) + "\"",
		       kCdn + name + "?a=1&amp;oh=s");
}

static media_item after(const std::string &text)
{
	media_item m;

	m.url = "complete";
	use_larger_video(text, &m);
	return m;
}

TEST(dash, takes_the_largest_picture_and_the_sound)
{
	const media_item m = after(manifest(
		video(720, 1280, 900, "small.mp4") +
		video(1080, 1920, 1000, "poor.mp4") +
		video(1080, 1920, 2000, "best.mp4") + kSound));

	EXPECT_EQ(m.url, kCdn + "best.mp4?a=1&oh=s");
	EXPECT_EQ(m.sound_url, kCdn + "sound.mp4?a=1&oh=s");
	EXPECT_EQ(m.width, 1080);
	EXPECT_EQ(m.height, 1920);
}

TEST(dash, keeps_the_complete_file_when_it_is_as_good)
{
	const std::string kSame[] = {
		"", "no xml", manifest(kSound),
		manifest(video(1280, 720, 9000, "v.mp4") + kSound),
		/* Without its sound, a larger picture is not better. */
		manifest(video(1920, 1080, 9000, "v.mp4")),
		manifest(version("mimeType=\"video/webm\" width=\"1920\" "
				 "height=\"1080\"", kCdn + "v.webm") + kSound),
		manifest(version("mimeType=\"video/mp4\" width=\"1920\" "
				 "height=\"1080\"", "/relative") + kSound),
		manifest("<BaseURL>" + kCdn + "</BaseURL>" + kSound),
	};

	for (const std::string &text : kSame) {
		const media_item m = after(text);

		EXPECT_EQ(m.url, "complete") << text;
		EXPECT_EQ(m.sound_url, "") << text;
		EXPECT_EQ(m.width, 0) << text;
	}
}
