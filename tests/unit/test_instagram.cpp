// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The fixtures have the structure of Instagram's pages, with made-up
 * names, IDs and texts. The mix of photos and a video in one of them is
 * put together from posts of either kind.
 */
#include <libsocial/platform/instagram/instagram.hpp>

#include "../support/fake_http.hpp"
#include "../support/fixture.hpp"

#include <gtest/gtest.h>

using namespace libsocial;

static const std::string kSite = "https://www.instagram.com/";
static const std::string kPost = kSite + "p/ExampleCod1/";
static const std::string kCdn = "https://scontent.example.cdninstagram.com/";

namespace {

class instagram_test : public testing::Test {
protected:
	error fetch(const std::string &fixture_name,
		    const std::string &link = kPost)
	{
		fake_http http;
		post p;

		http.on(kPost, { 200, fixture("instagram/" + fixture_name),
				 {}, {} });

		error e = fetch_post(all_platforms(), http, options, link, &p);

		got = std::move(p);
		urls = http.urls();
		return e;
	}

	client_options			options;
	post				got;
	std::vector<std::string>	urls;
};

} /* namespace */

TEST_F(instagram_test, takes_every_form_of_link)
{
	const std::string kLinks[] = {
		kPost, kSite + "p/ExampleCod1", kSite + "reel/ExampleCod1/?x=1",
		kSite + "reels/ExampleCod1/", kSite + "tv/ExampleCod1/",
		kSite + "example.owner/p/ExampleCod1/",
		kSite + "example.owner/reel/ExampleCod1/",
		"https://instagram.com/p/ExampleCod1/",
		"http://instagr.am/p/ExampleCod1/",
	};

	for (const std::string &link : kLinks) {
		EXPECT_FALSE(fetch("photo.html", link)) << link;
		EXPECT_EQ(urls, std::vector<std::string>{ kPost }) << link;
	}
	for (const char *other : { "", "example.owner/", "p/", "p/a%2Fb/",
				   "explore/tags/cat/", "stories/a/123/",
				   "p/a/b/c/", "accounts/login/" })
		EXPECT_EQ(platform_of(kSite + other), platform_id::unknown)
			<< other;
	EXPECT_EQ(platform_of("https://evil-instagram.com/p/a/"),
		  platform_id::unknown);
}

TEST_F(instagram_test, reads_every_item_in_order)
{
	const error e = fetch("several.html");

	ASSERT_FALSE(e) << e.message();
	EXPECT_EQ(got.platform, platform_id::instagram);
	EXPECT_EQ(got.id, "ExampleCod1");
	EXPECT_EQ(got.url, kPost);
	EXPECT_EQ(got.text, "Line one \xf0\x9f\xa5\xb3\n\nLine \"two\"");
	EXPECT_EQ(got.created_at, 1700000000);
	EXPECT_EQ(got.author.id, "3000000001");
	EXPECT_EQ(got.author.username, "example.owner");
	EXPECT_EQ(got.author.name, "Example Owner");
	EXPECT_EQ(got.author.url, kSite + "example.owner/");
	EXPECT_TRUE(got.complete) << got.missing;
	ASSERT_EQ(got.media.size(), 3u) << "a cover is not a photo";
	EXPECT_EQ(got.media[0].type, media_type::photo);
	EXPECT_EQ(got.media[0].id, "11");
	EXPECT_EQ(got.media[0].url, kCdn + "v/t51.82787-15/11_n.heic?stp="
		  "dst-jpg_e35_tt6&oh=signature&oe=00000000");
	EXPECT_EQ(got.media[0].width, 3000);
	EXPECT_EQ(got.media[0].height, 4000);
	EXPECT_EQ(got.media[1].type, media_type::video);
	EXPECT_EQ(got.media[1].url,
		  kCdn + "o1/v/12.mp4?_nc_vs=x&oh=signature");
	EXPECT_EQ(got.media[1].width, 0) << "the original's, not the file's";
	EXPECT_EQ(got.media[2].height, 1571);
}

TEST_F(instagram_test, reads_a_single_photo_or_video)
{
	EXPECT_FALSE(fetch("photo.html"));
	EXPECT_EQ(got.media.size(), 1u);
	EXPECT_EQ(got.text, "") << "it has none";
	EXPECT_TRUE(got.complete);

	EXPECT_FALSE(fetch("video.html"));
	ASSERT_EQ(got.media.size(), 1u);
	EXPECT_EQ(got.media[0].type, media_type::video);
	EXPECT_TRUE(got.complete);
}

TEST_F(instagram_test, takes_a_larger_video_only_when_told)
{
	EXPECT_FALSE(fetch("video.html"));
	EXPECT_EQ(got.media[0].sound_url, "");
	options.largest_video = true;
	EXPECT_FALSE(fetch("video.html"));
	ASSERT_EQ(got.media.size(), 1u);
	EXPECT_EQ(got.media[0].url, "https://video.example.cdninstagram.com/"
				    "big.mp4?a=1&oh=s");
	EXPECT_EQ(got.media[0].sound_url, "https://video.example."
		  "cdninstagram.com/sound.mp4?a=1&oh=s");
	EXPECT_EQ(got.media[0].height, 1920);
}

TEST_F(instagram_test, says_what_it_leaves_out)
{
	EXPECT_FALSE(fetch("unknown_item.html"));
	EXPECT_EQ(got.media.size(), 1u);
	EXPECT_FALSE(got.complete);
	EXPECT_NE(got.missing.find("77"), std::string::npos);
}

TEST_F(instagram_test, tells_the_failures_apart)
{
	EXPECT_EQ(fetch("missing.html").code(), errc::unavailable);
	EXPECT_EQ(fetch("no_data.html").code(), errc::layout_changed);
	EXPECT_EQ(fetch("restricted.html").code(), errc::login_required);

	fake_http http;

	http.redirect(kPost, "/accounts/login/?next=x");
	EXPECT_EQ(fetch_post(all_platforms(), http, client_options(), kPost,
			     &got).code(), errc::login_required);
}
