// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The fixtures have the structure of Threads' pages, with made-up names,
 * IDs and texts. In each of them a reply with a photo, which quotes the
 * post, comes before the post itself.
 */
#include <libsocial/platform/platform.hpp>

#include "../support/fake_http.hpp"
#include "../support/fixture.hpp"

#include <gtest/gtest.h>

using namespace libsocial;

static const std::string kSite = "https://www.threads.com/";
static const std::string kPost = kSite + "@example.owner/post/ExampleCod1";
static const std::string kText =
	"POV \xf0\x9f\x98\xad\n\nhi @someone_else there";

namespace {

class threads_test : public testing::Test {
protected:
	error fetch(const std::string &fixture_name,
		    const std::string &link = kPost)
	{
		fake_http http;
		post p;

		http.on(kPost, { 200, fixture("threads/" + fixture_name),
				 {}, {} });
		http.redirect(kSite + "t/ExampleCod1", kPost);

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

TEST_F(threads_test, takes_every_form_of_link)
{
	const std::vector<std::string> direct = { kPost };
	const std::vector<std::string> by_code = {
		kSite + "t/ExampleCod1", kPost
	};

	EXPECT_FALSE(fetch("text.html", kPost + "/?xmt=1&igshid=2"));
	EXPECT_EQ(urls, direct);
	for (const char *host : { "https://threads.com/",
				  "https://threads.net/",
				  "https://www.threads.net/" }) {
		EXPECT_FALSE(fetch("text.html", std::string(host) +
				   "@example.owner/post/ExampleCod1"));
		EXPECT_EQ(urls, direct);
	}
	EXPECT_FALSE(fetch("text.html", kSite + "t/ExampleCod1"));
	EXPECT_EQ(urls, by_code);
	EXPECT_FALSE(fetch("text.html", kSite + "post/ExampleCod1/"));
	EXPECT_EQ(urls, by_code);

	for (const char *other : { "", "@example.owner", "@example.owner/post/",
				   "example.owner/post/a", "@/post/a",
				   "@a%2Fb/post/a", "@a/post/a%2Fb",
				   "@a/replies/b", "search/a", "t/", "share/",
				   "share/a/b", "share/a%2Fb" })
		EXPECT_EQ(platform_of(kSite + other), platform_id::unknown)
			<< other;
}

TEST_F(threads_test, finds_the_post_of_a_shared_link)
{
	const std::string mark = "?xmt=x&slof=1";
	const std::string page = fixture("threads/text.html");
	const std::string link = "https://threads.net/share/ExampleShr/?xmt=y";
	fake_http http;

	const auto fetch = [&](const std::string &from) {
		http.requests.clear();
		return fetch_post(all_platforms(), http, options, from, &got);
	};

	/* The addresses with the mark are not asked, nor is it passed on. */
	http.redirect(kSite + "share/ExampleShr", kPost + mark);
	http.redirect(kSite + "share/ExampleSh2",
		      kSite + "t/ExampleCod1" + mark);
	http.redirect(kSite + "share/ExampleSh3",
		      kSite + "share/ExampleShr");
	http.redirect(kSite + "t/ExampleCod1", kPost);
	http.on(kPost, { 200, page, {}, {} });

	EXPECT_EQ(platform_of(link), platform_id::threads);
	EXPECT_FALSE(fetch(link));
	EXPECT_EQ(got.id, "ExampleCod1") << "not the code of the link";
	EXPECT_EQ(got.url, kPost);
	EXPECT_EQ(got.source_url, link);
	EXPECT_EQ(got.text, "Only text");
	EXPECT_EQ(http.urls(), (std::vector<std::string>{
				kSite + "share/ExampleShr", kPost }));

	EXPECT_FALSE(fetch(kSite + "share/ExampleSh2"));
	EXPECT_EQ(http.urls(), (std::vector<std::string>{
				kSite + "share/ExampleSh2",
				kSite + "t/ExampleCod1", kPost }));

	EXPECT_FALSE(fetch(kSite + "share/ExampleSh3"));
	EXPECT_EQ(got.id, "ExampleCod1");
}

TEST_F(threads_test, says_why_a_shared_link_leads_nowhere)
{
	fake_http http;

	const auto code = [&](const std::string &share) {
		return fetch_post(all_platforms(), http, options,
				  kSite + "share/" + share, &got).code();
	};

	http.on(kSite + "share/Wrong",
		{ 200, fixture("threads/missing.html"), {}, {} });
	http.redirect(kSite + "share/Front", kSite + "?error=invalid_post");
	http.redirect(kSite + "share/Profile", kSite + "@example.owner?xmt=x");
	http.redirect(kSite + "share/Feed", kSite + "custom_feed/1/?xmt=x");
	http.redirect(kSite + "share/Login", kSite + "login/?next=x");
	http.redirect(kSite + "share/Evil", "https://evil.example/");
	http.on(kSite + "share/Often", { 429, "", {}, {} });
	EXPECT_EQ(code("Wrong"), errc::unavailable);
	EXPECT_EQ(code("Front"), errc::unavailable);
	EXPECT_EQ(code("Profile"), errc::unsupported_url);
	EXPECT_EQ(code("Feed"), errc::unsupported_url) << "no post is gone";
	EXPECT_EQ(code("Login"), errc::login_required);
	EXPECT_EQ(code("Evil"), errc::refused_host);
	EXPECT_EQ(code("Often"), errc::rate_limited);
	EXPECT_EQ(http.requests.size(), 7u) << "followed a redirect";

	/* The link still works, and its post is gone. */
	http.redirect(kSite + "share/Gone", kPost + "?xmt=x");
	http.redirect(kPost, kSite + "?error=invalid_post");
	EXPECT_EQ(code("Gone"), errc::unavailable);
}

TEST_F(threads_test, reads_every_item_in_order)
{
	const error e = fetch("several.html");

	ASSERT_FALSE(e) << e.message();
	EXPECT_EQ(got.platform, platform_id::threads);
	EXPECT_EQ(got.id, "ExampleCod1");
	EXPECT_EQ(got.url, kPost);
	EXPECT_EQ(got.text, kText);
	EXPECT_EQ(got.created_at, 1700000000);
	EXPECT_EQ(got.author.username, "example.owner");
	EXPECT_EQ(got.author.id, "3000000001");
	EXPECT_TRUE(got.complete) << got.missing;
	ASSERT_EQ(got.media.size(), 2u);
	EXPECT_EQ(got.media[0].type, media_type::video);
	EXPECT_EQ(got.media[0].width, 720);
	EXPECT_EQ(got.media[1].type, media_type::photo);
	EXPECT_EQ(got.media[1].width, 1170);
}

TEST_F(threads_test, reads_text_alone)
{
	EXPECT_FALSE(fetch("text.html"));
	EXPECT_EQ(got.text, "Only text");
	EXPECT_TRUE(got.media.empty()) << "a link's preview is no media";
	ASSERT_EQ(got.links.size(), 1u);
	EXPECT_EQ(got.links[0].url, "https://example.com/");
	EXPECT_EQ(got.links[0].title, "A page");
	EXPECT_TRUE(got.complete) << got.missing;
}

TEST_F(threads_test, reads_a_single_photo_or_video)
{
	EXPECT_FALSE(fetch("photo.html"));
	EXPECT_EQ(got.media.size(), 1u);
	EXPECT_EQ(got.text, "");
	EXPECT_TRUE(got.complete);

	EXPECT_FALSE(fetch("video.html"));
	ASSERT_EQ(got.media.size(), 1u);
	EXPECT_EQ(got.media[0].type, media_type::video);
	EXPECT_EQ(got.media[0].width, 0) << "not known";
}

TEST_F(threads_test, takes_an_attached_photo_but_not_its_text)
{
	EXPECT_FALSE(fetch("attached.html"));
	EXPECT_EQ(got.text, kText);
	EXPECT_EQ(got.author.username, "example.owner");
	ASSERT_EQ(got.media.size(), 1u);
	EXPECT_EQ(got.media[0].id, "55");
	EXPECT_TRUE(got.complete) << got.missing;
}

TEST_F(threads_test, takes_a_larger_video_only_when_told)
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

TEST_F(threads_test, says_what_it_leaves_out)
{
	EXPECT_FALSE(fetch("quote.html"));
	EXPECT_TRUE(got.media.empty());
	EXPECT_FALSE(got.complete);
	EXPECT_NE(got.missing.find("quotes"), std::string::npos);

	EXPECT_FALSE(fetch("poll.html"));
	EXPECT_FALSE(got.complete);
	EXPECT_NE(got.missing.find("poll_attachment_info"), std::string::npos);

	EXPECT_FALSE(fetch("item.html"));
	EXPECT_EQ(got.media.size(), 1u);
	EXPECT_FALSE(got.complete);
}

TEST_F(threads_test, tells_the_failures_apart)
{
	EXPECT_EQ(fetch("no_data.html").code(), errc::layout_changed);

	fake_http http;

	http.redirect(kPost, kSite + "?error=invalid_post");
	EXPECT_EQ(fetch_post(all_platforms(), http, client_options(), kPost,
			     &got).code(), errc::unavailable);
	EXPECT_EQ(http.requests.size(), 1u) << "asked for the front page";

	http.on(kSite + "t/ExampleCod1",
		{ 200, fixture("threads/missing.html"), {}, {} });
	EXPECT_EQ(fetch_post(all_platforms(), http, client_options(),
			     kSite + "t/ExampleCod1", &got).code(),
		  errc::unavailable);
}
