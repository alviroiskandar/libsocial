// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The fixtures have the structure of Facebook's pages, with made-up
 * names, IDs and texts.
 */
#include <libsocial/platform/facebook/facebook.hpp>
#include <libsocial/platform/facebook/link.hpp>

#include "../support/fake_http.hpp"
#include "../support/fixture.hpp"

#include <gtest/gtest.h>

using namespace libsocial;

static const std::string kSite = "https://www.facebook.com/";
static const std::string kPost = kSite + "example.owner/posts/2000000000000001";
static const std::string kEmbed = kSite + "plugins/post.php?href="
	"https%3A%2F%2Fwww.facebook.com%2Fphoto.php%3Ffbid%3D1000000000000001"
	"&show_text=true";
static const std::string kText =
	"First line: \"quoted\" & <b>\n\nSecond \xf0\x9f\x98\xb3";
static const std::string kPhoto =
	"https://scontent.example.fbcdn.net/v/t39.30808-6/1000000000000001_n"
	".jpg?stp=dst-jpg_tt6&cstp=mx800x600&_nc_cat=1&oh=signature"
	"&oe=00000000";

/* "owner|id", or "no". */
static std::string parsed(const std::string &link)
{
	facebook_link l;
	url u;

	EXPECT_TRUE(url::parse(link, &u)) << link;
	if (!parse_facebook_link(u, &l))
		return "no";
	return (l.group.empty() ? l.owner : "group " + l.group) + "|" + l.id;
}

TEST(facebook_link, takes_every_form)
{
	const std::string named = "a.b|123", bare = "|123";

	EXPECT_EQ(parsed("https://fb.com/123"), bare);
	EXPECT_EQ(parsed(kSite + "123"), bare);
	EXPECT_EQ(parsed(kSite + "123/"), bare);
	EXPECT_EQ(parsed(kSite + "photo/?fbid=123&set=a.9"), bare);
	EXPECT_EQ(parsed(kSite + "photo?fbid=123"), bare);
	EXPECT_EQ(parsed(kSite + "photo.php?set=a.9&fbid=123"), bare);
	EXPECT_EQ(parsed(kSite + "a.b/posts/123"), named);
	EXPECT_EQ(parsed(kSite + "a.b/posts/some-title/123/?x=1"), named);
	EXPECT_EQ(parsed(kSite + "a.b/posts/pfbid0Ab"), "a.b|pfbid0Ab");
	EXPECT_EQ(parsed(kSite + "a.b/photos/123"), named);
	EXPECT_EQ(parsed(kSite + "a.b/photos/a.9/123/"), named);
	EXPECT_EQ(parsed(kSite + "77/posts/123"), "77|123");
	EXPECT_EQ(parsed(kSite + "permalink.php?story_fbid=123&id=77"),
		  "77|123");
	EXPECT_EQ(parsed("https://m.facebook.com/story.php?story_fbid=pfbid0A"
			 "&id=77"), "77|pfbid0A");
	EXPECT_EQ(parsed(kSite + "groups/77/posts/123/"), "group 77|123");
	EXPECT_EQ(parsed(kSite + "groups/a.b/permalink/123"), "group a.b|123");
	EXPECT_EQ(parsed(kSite + "groups/77/?multi_permalinks=123&x=y"),
		  "group 77|123");
	EXPECT_EQ(parsed("https://web.facebook.com/a.b/posts/123"), named);
	EXPECT_EQ(parsed("https://mbasic.facebook.com/a.b/posts/123"), named);
}

TEST(facebook_link, knows_the_links_of_videos)
{
	for (const char *path : { "reel/123", "reel/123/?s=x", "reels/123/",
				  "watch/?v=123", "watch?ref=a&v=123",
				  "video.php?v=123", "a.b/videos/123/",
				  "a.b/videos/some-title/123/" }) {
		facebook_link l;
		url u;

		ASSERT_TRUE(url::parse(kSite + path, &u));
		EXPECT_TRUE(parse_facebook_link(u, &l)) << path;
		EXPECT_TRUE(l.video) << path;
		EXPECT_EQ(l.id, "123") << path;
	}
}

TEST(facebook_link, knows_the_short_links_of_videos)
{
	const auto code = [](const std::string &link) {
		facebook_link l;
		url u;

		EXPECT_TRUE(url::parse(link, &u)) << link;
		return parse_facebook_link(u, &l) ? l.watch : "no";
	};

	EXPECT_EQ(code("https://fb.watch/aB1-x_Y/"), "aB1-x_Y");
	EXPECT_EQ(code("https://fb.watch/aB1?mibextid=x"), "aB1");
	EXPECT_EQ(code("https://www.fb.watch/aB1/"), "aB1");
	EXPECT_EQ(code("https://fb.watch/"), "no");
	EXPECT_EQ(code("https://fb.watch/a/b/"), "no");
	EXPECT_EQ(code("https://fb.watch/a%2Fb/"), "no");
	EXPECT_EQ(code("https://fb.watch/login/?next=x"), "no");
	EXPECT_EQ(code("https://fb.watch.evil.example/aB1/"), "no");
	EXPECT_EQ(platform_of("http://fb.watch/aB1/"), platform_id::facebook);
}

TEST(facebook_link, refuses_what_is_no_post)
{
	const char *const kOthers[] = {
		"", "a.b", "photo/", "photo/?fbid=", "photo/?fbid=1/../x",
		"photo.php?id=1", "permalink.php?story_fbid=1",
		"permalink.php?story_fbid=1&id=a/b", "a.b/posts/",
		"a.b/posts/title", "a.b/posts/x/y/1",
		"a%2Fb/posts/123", "share", "share/p/a-b", "share/x/abc",
		"share/p/abc/d", "groups/9", "groups/9/",
		"groups/9/posts/", "groups/9/posts/x", "groups/9/members/1",
		"groups/9/?multi_permalinks=1,2", "groups/a%2Fb/posts/1",
		"reel/abc", "reel/", "watch/", "watch/?v=pfbid0A",
		"a.b/videos/title", "login/?next=123",
		"a.b/posts/pfbid%2F1",
	};

	for (const char *other : kOthers)
		EXPECT_EQ(parsed(kSite + other), "no") << other;
	EXPECT_EQ(parsed("https://l.facebook.com/123"), "no");
	EXPECT_EQ(parsed("https://facebook.com.evil.example/123"), "no");
	EXPECT_EQ(parsed("https://notfb.com/123"), "no");
}

namespace {

class facebook_test : public testing::Test {
protected:
	void SetUp(void) override
	{
		options.retry_delay = std::chrono::milliseconds(0);
	}

	void on(const std::string &url, const std::string &name)
	{
		http.on(url, { 200, fixture("facebook/" + name), {}, {} });
	}

	error fetch(const std::string &link)
	{
		got = post();
		return fetch_post(all_platforms(), http, options, link, &got);
	}

	fake_http	http;
	client_options	options;
	post		got;
};

} /* namespace */

TEST_F(facebook_test, reads_the_post_and_not_its_neighbors)
{
	on(kPost, "full.html");

	const error e = fetch(kPost);

	ASSERT_FALSE(e) << e.message();
	EXPECT_EQ(got.platform, platform_id::facebook);
	EXPECT_EQ(got.id, "2000000000000001");
	EXPECT_EQ(got.url, kPost);
	EXPECT_EQ(got.text, kText);
	EXPECT_EQ(got.created_at, 1700000000);
	EXPECT_EQ(got.author.id, "3000000000000001");
	EXPECT_EQ(got.author.name, "Example Owner");
	EXPECT_EQ(got.author.username, "example.owner");
	EXPECT_EQ(got.author.url, kSite + "example.owner");
	EXPECT_TRUE(got.complete) << got.missing;
	ASSERT_EQ(got.media.size(), 1u);
	EXPECT_EQ(got.media[0].type, media_type::photo);
	EXPECT_EQ(got.media[0].id, "1000000000000001");
	EXPECT_EQ(got.media[0].url, kPhoto) << "in full size";
	EXPECT_EQ(got.media[0].width, 800);
	EXPECT_EQ(got.media[0].height, 600);
	EXPECT_EQ(got.media[0].description, "May be an image of a cat");
	EXPECT_EQ(http.requests.size(), 1u);
}

TEST_F(facebook_test, reads_every_photo_in_order)
{
	on(kPost, "album.html");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_TRUE(got.complete) << got.missing;
	ASSERT_EQ(got.media.size(), 3u);
	EXPECT_EQ(got.media[0].id, "11");
	EXPECT_EQ(got.media[1].id, "12");
	EXPECT_EQ(got.media[2].id, "13");
	EXPECT_EQ(got.media[1].url,
		  "https://scontent.example.fbcdn.net/v/t39.30808-6/12_n.jpg"
		  "?stp=dst-jpg_tt6&cstp=mx2000x1840&oh=signature");
	EXPECT_EQ(got.media[1].width, 2000);
	EXPECT_EQ(got.media[1].height, 1840);
	EXPECT_EQ(got.media[1].description, "May be a picture of 12");
}

TEST_F(facebook_test, reads_videos_among_photos)
{
	on(kPost, "album_mixed.html");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_TRUE(got.complete) << got.missing;
	ASSERT_EQ(got.media.size(), 2u);
	EXPECT_EQ(got.media[0].type, media_type::video);
	EXPECT_EQ(got.media[0].id, "12");
	EXPECT_EQ(got.media[0].url, "https://video.example.fbcdn.net/o1/v/"
		  "12_hd.mp4?oh=signature");
	EXPECT_EQ(got.media[0].width, 0);
	EXPECT_EQ(got.media[1].type, media_type::photo);
	EXPECT_EQ(got.media[1].id, "11");
	EXPECT_EQ(http.requests.size(), 1u);
}

TEST_F(facebook_test, takes_a_larger_video_only_when_told)
{
	const std::string big = "https://video.example.fbcdn.net/big.mp4"
				"?a=1&oh=s";

	options.largest_video = true;
	on(kPost, "album_mixed.html");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_EQ(got.media[0].url, big);
	EXPECT_EQ(got.media[0].width, 1080);
	EXPECT_NE(got.media[0].sound_url, "");
	EXPECT_EQ(got.media[1].sound_url, "") << "a photo";

	on(kSite + "reel/4000000000000001", "reel.html");
	EXPECT_FALSE(fetch(kSite + "reel/4000000000000001"));
	EXPECT_EQ(got.media[0].url, big);
	EXPECT_NE(got.media[0].sound_url, "");
}

TEST_F(facebook_test, looks_for_the_file_of_a_video_on_its_page)
{
	std::string reel = fixture("facebook/reel_sd.html");

	for (std::size_t at; (at = reel.find("4000000000000001")) !=
	     std::string::npos;)
		reel.replace(at, 16, "12");
	on(kPost, "album_nofile.html");
	http.on(kSite + "reel/12", { 200, reel, {}, {} });
	EXPECT_FALSE(fetch(kPost));
	EXPECT_TRUE(got.complete) << got.missing;
	ASSERT_EQ(got.media.size(), 2u);
	EXPECT_EQ(got.media[1].url, "https://video.example.fbcdn.net/o1/v/"
		  "12_sd.mp4?oh=signature");
	EXPECT_EQ(got.id, "2000000000000001");
}

TEST_F(facebook_test, reads_a_post_with_one_video)
{
	on(kPost, "video.html");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_EQ(got.text, "A video");
	EXPECT_TRUE(got.complete) << got.missing;
	ASSERT_EQ(got.media.size(), 1u);
	EXPECT_EQ(got.media[0].type, media_type::video);
}

TEST_F(facebook_test, reads_a_post_in_a_group)
{
	const std::string at = kSite + "groups/77/posts/2000000000000001";

	on(at, "group.html");
	EXPECT_FALSE(fetch(kSite + "groups/77/?multi_permalinks="
			   "2000000000000001&x=recently_seen"));
	EXPECT_EQ(http.urls(), std::vector<std::string>{ at });
	EXPECT_EQ(got.id, "2000000000000001");
	EXPECT_EQ(got.url, kSite + "groups/example.group/posts/"
			   "2000000000000001");
	EXPECT_EQ(got.author.name, "Example Owner");
	EXPECT_EQ(got.author.id, "pfbid0Author");
	EXPECT_EQ(got.author.username, "") << "the group is not the author";
	EXPECT_EQ(got.author.url, "");
	EXPECT_EQ(got.media.size(), 2u);
	EXPECT_TRUE(got.complete) << got.missing;

	http = fake_http();
	on(at, "group_preview.html");
	EXPECT_FALSE(fetch(kSite + "groups/77/permalink/2000000000000001/"));
	EXPECT_EQ(got.author.name, "") << "the title is not the author";
	EXPECT_FALSE(got.complete);
}

TEST_F(facebook_test, asks_for_the_name_of_an_author_only_when_told_to)
{
	const std::string at = kSite + "groups/77/posts/2000000000000001";
	const std::string profile = kSite + "profile.php?id=pfbid0Author";

	/* Where it redirects to is not asked. */
	http.redirect(profile, kSite + "example.owner/");
	on(at, "group.html");
	on(kPost, "full.html");
	EXPECT_FALSE(fetch(at));
	EXPECT_EQ(got.author.username, "");
	EXPECT_EQ(http.urls(), std::vector<std::string>{ at });

	options.find_username = true;
	EXPECT_FALSE(fetch(at));
	EXPECT_EQ(got.author.username, "example.owner");
	EXPECT_EQ(got.author.url, kSite + "example.owner");
	EXPECT_EQ(got.author.id, "pfbid0Author");
	EXPECT_EQ(http.urls(), (std::vector<std::string>{ at, at, profile }));

	EXPECT_FALSE(fetch(kPost));
	EXPECT_EQ(http.requests.size(), 4u) << "the name was known";
}

TEST_F(facebook_test, does_without_the_name_of_an_author)
{
	const std::string at = kSite + "groups/77/posts/2000000000000001";
	const std::string profile = kSite + "profile.php?id=pfbid0Author";
	const char *const kElsewhere[] = {
		"https://www.facebook.com/login/?next=x",
		"https://www.facebook.com/checkpoint/",
		"https://www.facebook.com/people/Example/123/",
		"https://www.facebook.com/123/",
		"https://www.facebook.com/home.php",
		"https://www.facebook.com/a%2Fb/",
		"https://www.facebook.com/",
		"https://evil.example/example.owner/",
	};

	options.find_username = true;
	for (const char *to : kElsewhere) {
		http = fake_http();
		on(at, "group.html");
		http.redirect(profile, to);
		http.on(to, { 200, "a page", {}, {} });
		EXPECT_FALSE(fetch(at)) << to;
		EXPECT_EQ(got.author.username, "") << to;
		EXPECT_EQ(got.author.url, "") << to;
		EXPECT_EQ(got.author.name, "Example Owner") << to;
		EXPECT_TRUE(got.complete) << to;
	}

	for (int status : { 200, 429, 500 }) {
		http = fake_http();
		on(at, "group.html");
		http.on(profile, { status, "a page", {}, {} });
		EXPECT_FALSE(fetch(at)) << status;
		EXPECT_EQ(got.author.username, "") << status;
		EXPECT_TRUE(got.complete) << status;
	}
}

TEST_F(facebook_test, keeps_the_link_that_a_post_shows)
{
	for (const char *name : { "link.html", "link_wrapped.html" }) {
		http = fake_http();
		on(kPost, name);
		EXPECT_FALSE(fetch(kPost));
		EXPECT_TRUE(got.complete) << got.missing;
		EXPECT_TRUE(got.media.empty()) << "the other page's picture";
		ASSERT_EQ(got.links.size(), 1u);
		EXPECT_EQ(got.links[0].url, "https://news.example.com/a?id=1");
		EXPECT_EQ(got.links[0].title, "An \"article\"");
	}

	http = fake_http();
	on(kPost, "link_odd.html");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_FALSE(got.complete);
	EXPECT_TRUE(got.links.empty());

	http = fake_http();
	on(kPost, "link_preview.html");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_FALSE(got.complete);
	EXPECT_TRUE(got.media.empty()) << "the other page's picture";
}

TEST_F(facebook_test, finds_what_a_shared_link_leads_to)
{
	const std::string mark = "?rdid=x&share_url=y";

	/* Where these redirect to is not asked: it wants a login. */
	http.redirect(kSite + "share/p/1AbC/", kSite + "story.php?story_fbid="
		      "2000000000000001&id=example.owner&rdid=x");
	http.redirect(kSite + "share/1AbD/", kPost + "/" + mark);
	http.redirect(kSite + "share/r/1AbE/",
		      kSite + "reel/4000000000000001/" + mark);
	on(kPost, "full.html");
	on(kSite + "reel/4000000000000001", "reel.html");

	EXPECT_FALSE(fetch(kSite + "share/p/1AbC/?mibextid=z"));
	EXPECT_EQ(got.id, "2000000000000001");
	EXPECT_EQ(http.urls(), (std::vector<std::string>{
				kSite + "share/p/1AbC/", kPost }));
	EXPECT_FALSE(fetch(kSite + "share/1AbD"));
	EXPECT_EQ(got.id, "2000000000000001");
	EXPECT_FALSE(fetch(kSite + "share/r/1AbE/"));
	EXPECT_EQ(got.id, "4000000000000001");
}

TEST_F(facebook_test, finds_the_video_of_a_short_link)
{
	const std::string embed = kSite + "plugins/video.php?href="
		"https%3A%2F%2Ffb.watch%2FaB1-x%2F&show_text=true";
	const std::string reel = kSite + "reel/4000000000000001";

	/* Another video, which the text links to, comes first there. */
	on(embed, "embed_video.html");
	on(reel, "reel.html");
	EXPECT_FALSE(fetch("https://fb.watch/aB1-x/?mibextid=y"));
	EXPECT_EQ(got.id, "4000000000000001");
	EXPECT_EQ(got.media.size(), 1u);
	EXPECT_EQ(http.urls(), (std::vector<std::string>{ embed, reel }));

	/* The share button may give out one. */
	http.redirect(kSite + "share/v/1AbC/", "https://fb.watch/aB1-x/");
	EXPECT_FALSE(fetch(kSite + "share/v/1AbC/"));
	EXPECT_EQ(got.id, "4000000000000001");
}

TEST_F(facebook_test, says_why_a_short_link_has_no_video)
{
	const std::string embed = kSite + "plugins/video.php?href="
		"https%3A%2F%2Ffb.watch%2FaB1%2F&show_text=true";

	on(embed, "embed_video_missing.html");
	EXPECT_EQ(fetch("https://fb.watch/aB1/").code(), errc::unavailable);

	http = fake_http();
	http.on(embed, { 200, "<script>{\"video_id\":\"1\"}</script>",
			 {}, {} });
	EXPECT_EQ(fetch("https://fb.watch/aB1/").code(),
		  errc::layout_changed);
	EXPECT_EQ(http.requests.size(), 1u);
}

TEST_F(facebook_test, says_why_a_shared_link_leads_nowhere)
{
	on(kSite + "share/p/1AbC/", "missing.html");
	http.redirect(kSite + "share/1AbD/", kSite + "example.owner/?rdid=x");
	http.redirect(kSite + "share/1AbE/", "https://evil.example/");
	http.redirect(kSite + "share/1AbF/", kSite + "login/?next=x");
	EXPECT_EQ(fetch(kSite + "share/p/1AbC/").code(),
		  errc::login_required);
	EXPECT_EQ(fetch(kSite + "share/1AbD/").code(), errc::unsupported_url);
	EXPECT_EQ(fetch(kSite + "share/1AbE/").code(), errc::refused_host);
	EXPECT_EQ(fetch(kSite + "share/1AbF/").code(), errc::login_required);
	EXPECT_EQ(http.requests.size(), 4u);
}

TEST_F(facebook_test, asks_for_the_rest_of_a_large_album)
{
	const std::string kAlbum =
		kSite + "media/set/?set=pcb.2000000000000001";

	on(kPost, "album_cut.html");
	on(kAlbum, "album_page.html");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_TRUE(got.complete) << got.missing;
	ASSERT_EQ(got.media.size(), 9u);
	for (std::size_t i = 0; i < 9; i++)
		EXPECT_EQ(got.media[i].id, std::to_string(11 + i));
	EXPECT_EQ(got.media[0].width, 2000) << "from the post's page";
	EXPECT_EQ(got.media[8].url,
		  "https://scontent.example.fbcdn.net/v/t39.30808-6/19_n.jpg"
		  "?stp=dst-jpg_tt6&cstp=mx2048x1365&oh=signature");
	EXPECT_EQ(got.media[8].width, 2048) << "not that of the small one";
	EXPECT_EQ(got.media[8].height, 1365);
	EXPECT_EQ(http.requests.size(), 2u);
}

TEST_F(facebook_test, counts_what_is_missing_of_an_album)
{
	const std::string kAlbum =
		kSite + "media/set/?set=pcb.2000000000000001";

	on(kPost, "album_cut.html");
	on(kAlbum, "album_page_part.html");
	on(kSite + "reel/14", "missing.html");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_EQ(got.media.size(), 3u);
	EXPECT_FALSE(got.complete);
	EXPECT_NE(got.missing.find("the video 14"), std::string::npos)
		<< "its page does not come";
	EXPECT_NE(got.missing.find("5 of its 9"), std::string::npos)
		<< got.missing;

	/* Neither a login page nor another album is a reason to fail. */
	http = fake_http();
	on(kPost, "album_cut.html");
	http.redirect(kAlbum, kSite + "login/?next=x");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_EQ(got.media.size(), 2u);
	EXPECT_NE(got.missing.find("7 of its 9"), std::string::npos)
		<< got.missing;
}

TEST_F(facebook_test, resolves_a_photo_id)
{
	const char *const kLinks[] = {
		"https://fb.com/1000000000000001",
		"https://www.facebook.com/1000000000000001",
		"https://www.facebook.com/photo/?fbid=1000000000000001&set=a.1",
	};

	on(kEmbed, "embed.html");
	on(kPost, "full.html");
	for (const char *link : kLinks) {
		http.requests.clear();
		EXPECT_FALSE(fetch(link)) << link;
		EXPECT_EQ(got.id, "2000000000000001");
		EXPECT_EQ(got.source_url, link);
		EXPECT_EQ(http.urls(),
			  (std::vector<std::string>{ kEmbed, kPost }));
	}
}

TEST_F(facebook_test, asks_again_for_a_page_without_the_data)
{
	on(kPost, "preview.html");
	on(kPost, "preview.html");
	on(kPost, "full.html");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_TRUE(got.complete) << got.missing;
	EXPECT_EQ(http.requests.size(), 3u);
}

TEST_F(facebook_test, makes_do_with_the_preview)
{
	on(kEmbed, "embed.html");
	on(kPost, "preview.html");
	EXPECT_FALSE(fetch("https://fb.com/1000000000000001"));
	EXPECT_EQ(http.requests.size(), 7u);
	EXPECT_FALSE(got.complete);
	EXPECT_NE(got.missing.find("shares another one"), std::string::npos)
		<< "whose text and photo these may be";
	EXPECT_EQ(got.id, "2000000000000001");
	EXPECT_EQ(got.text, kText);
	EXPECT_EQ(got.author.name, "Example Owner");
	EXPECT_EQ(got.created_at, 1700000000) << "from the page to embed";
	ASSERT_EQ(got.media.size(), 1u);
	EXPECT_EQ(got.media[0].url, kPhoto);
}

TEST_F(facebook_test, reads_posts_without_a_photo)
{
	on(kPost, "text.html");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_EQ(got.text, "Only text");
	EXPECT_TRUE(got.media.empty());
	EXPECT_TRUE(got.complete) << got.missing;
}

TEST_F(facebook_test, does_not_take_the_authors_picture_for_a_photo)
{
	on(kPost, "text_preview.html");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_TRUE(got.media.empty());
	EXPECT_FALSE(got.complete);
}

TEST_F(facebook_test, says_what_it_leaves_out)
{
	on(kPost + "5", "album_uncounted.html");
	EXPECT_FALSE(fetch(kPost + "5"));
	EXPECT_EQ(got.media.size(), 1u);
	EXPECT_FALSE(got.complete);

	on(kPost + "3", "shared.html");
	EXPECT_FALSE(fetch(kPost + "3"));
	EXPECT_FALSE(got.complete);
	EXPECT_NE(got.missing.find("shares"), std::string::npos);
	EXPECT_EQ(got.shared, nullptr) << "the page has only its number";
}

TEST_F(facebook_test, keeps_a_shared_post_apart_from_the_one_that_shares)
{
	on(kPost, "shared_photo.html");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_TRUE(got.complete) << got.missing;
	EXPECT_EQ(got.id, "2000000000000001");
	EXPECT_EQ(got.text, "Look at this");
	EXPECT_EQ(got.author.name, "Example Owner");
	EXPECT_EQ(got.created_at, 1700000000);
	EXPECT_TRUE(got.media.empty()) << "the photo is the other's";

	ASSERT_NE(got.shared, nullptr);
	EXPECT_EQ(got.shared->platform, platform_id::facebook);
	EXPECT_EQ(got.shared->id, "2000000000000009");
	EXPECT_EQ(got.shared->url,
		  kSite + "other.owner/posts/2000000000000009");
	EXPECT_EQ(got.shared->source_url, "");
	EXPECT_EQ(got.shared->text, "The other's text");
	EXPECT_EQ(got.shared->author.id, "3000000000000009");
	EXPECT_EQ(got.shared->author.name, "Other Owner");
	EXPECT_EQ(got.shared->author.username, "other.owner");
	EXPECT_EQ(got.shared->created_at, 1600000000);
	EXPECT_TRUE(got.shared->complete) << got.shared->missing;
	EXPECT_EQ(got.shared->shared, nullptr);
	ASSERT_EQ(got.shared->media.size(), 1u);
	EXPECT_EQ(got.shared->media[0].url, kPhoto);
	EXPECT_EQ(http.requests.size(), 1u);
}

TEST_F(facebook_test, reads_a_shared_album_and_a_post_without_a_text)
{
	const std::string kAlbum =
		kSite + "media/set/?set=pcb.2000000000000001";

	on(kPost, "shared_silent.html");
	on(kAlbum, "album_page.html");
	EXPECT_FALSE(fetch(kPost));
	EXPECT_TRUE(got.complete) << got.missing;
	EXPECT_EQ(got.text, "") << "the other's text is not its own";
	EXPECT_TRUE(got.media.empty());
	ASSERT_NE(got.shared, nullptr);
	EXPECT_EQ(got.shared->media.size(), 9u);

	http = fake_http();
	on(kPost, "shared_silent.html");
	on(kAlbum, "missing.html");
	EXPECT_FALSE(fetch(kPost));
	ASSERT_NE(got.shared, nullptr);
	EXPECT_FALSE(got.shared->complete);
	EXPECT_FALSE(got.complete) << "nor is the one that shares it";
	EXPECT_NE(got.missing.find(got.shared->missing), std::string::npos);
}

TEST_F(facebook_test, reads_a_shared_video)
{
	on(kPost, "shared_video.html");
	EXPECT_FALSE(fetch(kPost));
	ASSERT_NE(got.shared, nullptr);
	EXPECT_EQ(got.shared->id, "4000000000000001") << "that of the video";
	EXPECT_EQ(got.shared->url, kSite + "reel/4000000000000001");
	ASSERT_EQ(got.shared->media.size(), 1u);
	EXPECT_EQ(got.shared->media[0].type, media_type::video);
	EXPECT_NE(got.shared->media[0].url, "");
}

TEST_F(facebook_test, reads_a_post_shared_from_a_group)
{
	const std::string profile = kSite + "profile.php?id=pfbid0Author";

	options.find_username = true;
	on(kPost, "shared_group.html");
	http.redirect(profile, kSite + "other.owner/");
	EXPECT_FALSE(fetch(kPost));
	ASSERT_NE(got.shared, nullptr);
	EXPECT_EQ(got.shared->url,
		  kSite + "groups/88/posts/2000000000000009");
	EXPECT_EQ(got.shared->author.username, "other.owner");
	EXPECT_EQ(http.urls(), (std::vector<std::string>{ kPost, profile }));

	/* That one shares yet another, of which the page says no more. */
	EXPECT_EQ(got.shared->shared, nullptr);
	EXPECT_FALSE(got.shared->complete);
	EXPECT_FALSE(got.complete);
}

TEST_F(facebook_test, reads_a_video_by_every_link)
{
	const std::string id = "4000000000000001";
	const std::string reel = kSite + "reel/" + id;
	const std::string embed = kSite + "plugins/post.php?href=https%3A%2F"
		"%2Fwww.facebook.com%2Fphoto.php%3Ffbid%3D" + id +
		"&show_text=true";
	const std::string named = kSite + "example.owner/posts/" + id;
	const struct {
		std::string			link;
		std::vector<std::string>	asked;
	} kLinks[] = {
		{ reel + "/?x=1", { reel } },
		{ kSite + "watch/?v=" + id, { reel } },
		{ kSite + "example.owner/videos/a-title/" + id, { reel } },
		{ named, { named, reel } },
		{ kSite + id, { embed, reel } },
	};

	on(reel, "reel.html");
	on(named, "video_permalink.html");
	on(embed, "embed_missing.html");
	for (const auto &l : kLinks) {
		http.requests.clear();

		const error e = fetch(l.link);

		ASSERT_FALSE(e) << l.link << ": " << e.message();
		EXPECT_EQ(http.urls(), l.asked);
		EXPECT_EQ(got.id, id);
		EXPECT_EQ(got.url, reel);
		EXPECT_EQ(got.text, "A \"video\" \xf0\x9f\x98\xbb");
		EXPECT_EQ(got.created_at, 1700000000);
		EXPECT_EQ(got.author.id, "3000000000000001");
		EXPECT_EQ(got.author.name, "Example Owner");
		EXPECT_EQ(got.author.username, "example.owner");
		EXPECT_TRUE(got.complete) << got.missing;
		ASSERT_EQ(got.media.size(), 1u);
		EXPECT_EQ(got.media[0].type, media_type::video);
		EXPECT_EQ(got.media[0].url, "https://video.example.fbcdn.net/"
			  "o1/v/4000000000000001_hd.mp4?oh=signature");
		EXPECT_EQ(got.media[0].width, 0) << "the original's";
	}
}

TEST_F(facebook_test, tells_the_failures_of_videos_apart)
{
	const std::string reel = kSite + "reel/4000000000000001";

	on(reel, "reel_sd.html");
	on(reel, "reel_no_file.html");
	on(reel, "reel_no_data.html");
	on(reel, "missing.html");
	EXPECT_FALSE(fetch(reel));
	EXPECT_EQ(fetch(reel).code(), errc::ok);
	EXPECT_TRUE(got.media.empty());
	EXPECT_FALSE(got.complete);
	EXPECT_EQ(fetch(reel).code(), errc::layout_changed);
	EXPECT_EQ(fetch(reel).code(), errc::unavailable);
}

TEST_F(facebook_test, tells_missing_posts_from_hidden_ones)
{
	on(kPost, "missing.html");
	EXPECT_EQ(fetch(kPost).code(), errc::unavailable);

	on(kEmbed, "embed_missing.html");
	on(kSite + "reel/1000000000000001", "missing.html");
	EXPECT_EQ(fetch("https://fb.com/1000000000000001").code(),
		  errc::login_required);

	/* What went wrong while looking for a video is not hidden. */
	http = fake_http();
	on(kEmbed, "embed_missing.html");
	http.on(kSite + "reel/1000000000000001", { 429, "", {}, {} });
	EXPECT_EQ(fetch("https://fb.com/1000000000000001").code(),
		  errc::rate_limited);

	http.redirect(kPost + "9", kSite + "login/?next=x");
	http.requests.clear();
	EXPECT_EQ(fetch(kPost + "9").code(), errc::login_required);
	EXPECT_EQ(http.requests.size(), 1u) << "asked for the login page";
}

TEST_F(facebook_test, survives_pages_cut_off)
{
	const std::string whole = fixture("facebook/full.html");

	for (std::size_t n = 0; n < whole.size(); n += 97) {
		fake_http cut;

		cut.on(kPost, { 200, whole.substr(0, n), {}, {} });
		post p;
		const error e = fetch_post(all_platforms(), cut, options,
					   kPost, &p);

		/* All of the post, or it says so. */
		EXPECT_TRUE(e || !p.complete || p.text == kText) << n;
	}
}

TEST(facebook, media_come_from_its_servers_only)
{
	facebook_module m;
	url u;

	ASSERT_TRUE(url::parse(kPhoto, &u));
	EXPECT_FALSE(m.check_media(u));
	ASSERT_TRUE(url::parse("https://fbcdn.net.evil.example/x", &u));
	EXPECT_EQ(m.check_media(u).code(), errc::refused_host);
}
