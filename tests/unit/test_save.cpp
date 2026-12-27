// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/save.hpp>
#include <libsocial/util/json.hpp>
#include <libsocial/util/json_writer.hpp>

#include "../support/fake_http.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

using namespace libsocial;
namespace fs = std::filesystem;

static const std::string kJpeg("\xff\xd8\xff\xe0\0\x10JFIF and the rest", 24);
static const std::string kCdn = "https://a.fbcdn.net/";

namespace {

class save_test : public testing::Test {
protected:
	void SetUp(void) override
	{
		std::string t = (fs::temp_directory_path() /
				 "libsocial-save-XXXXXX").string();

		ASSERT_NE(mkdtemp(t.data()), nullptr);
		dir = t;
		p.platform = platform_id::facebook;
		p.id = "42";
		p.url = "https://www.facebook.com/a/posts/42";
		p.source_url = "https://fb.com/41";
		p.author.name = "A \"B\"";
		p.text = "one\ntwo \xf0\x9f\x98\xb3";
		p.created_at = 1781008256;
		http.on(kCdn + "1.heic",
			{ 200, kJpeg, {{"Last-Modified",
			  "Tue, 09 Jun 2026 12:30:56 GMT"}}, {} });
		http.on(kCdn + "2", { 200, "\x89PNG\r\n\x1a\n....", {}, {} });
		add(kCdn + "1.heic");
		add(kCdn + "2");
	}

	void TearDown(void) override { fs::remove_all(dir); }

	void add(const std::string &url)
	{
		media_item m;

		m.url = url;
		p.media.push_back(m);
	}

	error save(void)
	{
		client_options o;

		o.http = std::shared_ptr<http_client>(&http,
						      [](http_client *) {});
		return client(o).save(p, dir.string(), options, &files);
	}

	std::string content(const std::string &name) const
	{
		std::ifstream in(dir / name, std::ios::binary);

		return std::string(std::istreambuf_iterator<char>(in), {});
	}

	/* Hidden ones too: none may be left behind. */
	std::vector<std::string> names(void) const
	{
		std::vector<std::string> out;

		for (const auto &e : fs::directory_iterator(dir))
			out.push_back(e.path().filename().string());
		std::sort(out.begin(), out.end());
		return out;
	}

	fs::path	dir;
	fake_http	http;
	post		p;
	save_options	options;
	saved_files	files;
};

using list = std::vector<std::string>;

} /* namespace */

TEST_F(save_test, writes_media_text_and_metadata)
{
	p.media[0].width = 800;
	p.media[0].height = 600;
	p.media[0].id = "41";
	p.links = {{ "https://example.com/", "A page" }};
	p.title = "A title";

	const error e = save();

	ASSERT_FALSE(e) << e.message();
	EXPECT_EQ(names(), (list{ "facebook-42-1.jpg", "facebook-42-2.png",
				  "facebook-42.json", "facebook-42.txt" }));
	EXPECT_EQ(content("facebook-42-1.jpg"), kJpeg);
	EXPECT_EQ(content("facebook-42.txt"), p.text + "\n");
	EXPECT_EQ(files.media.size(), 2u);
	EXPECT_EQ(files.media[0], (dir / "facebook-42-1.jpg").string());
	EXPECT_EQ(files.metadata, (dir / "facebook-42.json").string());

	struct stat st;

	ASSERT_EQ(stat(files.media[0].c_str(), &st), 0);
	EXPECT_EQ(st.st_mtime, 1781008256);

	json_document doc;
	json_object o;
	std::int64_t n = 0;

	ASSERT_TRUE(doc.parse(content("facebook-42.json")));
	ASSERT_TRUE(doc.find([](const json_object &) { return true; }, &o));
	EXPECT_EQ(json_string(o, "/platform"), "facebook");
	EXPECT_EQ(json_string(o, "/id"), "42");
	EXPECT_EQ(json_string(o, "/source_url"), "https://fb.com/41");
	EXPECT_EQ(json_string(o, "/author/name"), "A \"B\"");
	EXPECT_EQ(json_string(o, "/title"), "A title");
	EXPECT_EQ(json_string(o, "/text"), p.text);
	EXPECT_EQ(json_string(o, "/created_at"), "2026-06-09T12:30:56Z");
	EXPECT_EQ(json_string(o, "/links/0/url"), "https://example.com/");
	EXPECT_EQ(json_string(o, "/links/0/title"), "A page");
	EXPECT_EQ(json_string(o, "/media/0/file"), "facebook-42-1.jpg");
	EXPECT_EQ(json_string(o, "/media/0/mime_type"), "image/jpeg");
	EXPECT_TRUE(json_get(o, "/media/0/width", &n));
	EXPECT_EQ(n, 800);
	EXPECT_TRUE(json_get(o, "/media/0/size", &n));
	EXPECT_EQ(n, 24);
	EXPECT_FALSE(json_get(o, "/media/1/width", &n)) << "not known";
	EXPECT_EQ(content("facebook-42.json").find("fbcdn"),
		  std::string::npos);
}

TEST_F(save_test, a_text_alone_needs_no_request)
{
	p.media.clear();
	ASSERT_FALSE(save());
	EXPECT_EQ(names(), (list{ "facebook-42.json", "facebook-42.txt" }));
	EXPECT_EQ(content("facebook-42.json").find("title"),
		  std::string::npos) << "it has none";
	EXPECT_TRUE(http.requests.empty());
}

TEST_F(save_test, writes_no_empty_text)
{
	p.text.clear();
	p.media.pop_back();
	ASSERT_FALSE(save());
	EXPECT_EQ(names(), (list{ "facebook-42-1.jpg", "facebook-42.json" }));
	EXPECT_EQ(files.text, "");
}

TEST_F(save_test, saves_the_post_that_is_shared)
{
	const auto other = std::make_shared<post>();

	other->id = "7";
	other->text = "theirs";
	other->author.name = "Someone";
	other->media = { p.media[1] };
	p.shared = other;

	const error e = save();

	ASSERT_FALSE(e) << e.message();
	EXPECT_EQ(names(), (list{ "facebook-42-1.jpg", "facebook-42-2.png",
				  "facebook-42-shared-1.png",
				  "facebook-42-shared.txt", "facebook-42.json",
				  "facebook-42.txt" }));
	EXPECT_EQ(content("facebook-42-shared.txt"), "theirs\n");
	EXPECT_EQ(files.media.size(), 2u);
	EXPECT_EQ(files.shared_media, (list{
			(dir / "facebook-42-shared-1.png").string() }));
	EXPECT_EQ(files.shared_text, (dir / "facebook-42-shared.txt").string());

	json_document doc;
	json_object o;

	ASSERT_TRUE(doc.parse(content("facebook-42.json")));
	ASSERT_TRUE(doc.find([](const json_object &) { return true; }, &o));
	EXPECT_EQ(json_string(o, "/id"), "42");
	EXPECT_EQ(json_string(o, "/shared/platform"), "facebook");
	EXPECT_EQ(json_string(o, "/shared/id"), "7");
	EXPECT_EQ(json_string(o, "/shared/text"), "theirs");
	EXPECT_EQ(json_string(o, "/shared/author/name"), "Someone");
	EXPECT_EQ(json_string(o, "/shared/media/0/file"),
		  "facebook-42-shared-1.png");
	EXPECT_EQ(json_string(o, "/shared/saved_by"), "");
	EXPECT_NE(json_string(o, "/saved_by"), "");
}

TEST_F(save_test, a_failure_with_the_shared_post_leaves_nothing_behind)
{
	p.shared = std::make_shared<post>();
	p.shared->media = { p.media[0] };
	p.shared->media[0].url = kCdn + "expired";
	http.on(kCdn + "expired", { 403, "", {}, {} });
	EXPECT_TRUE(save());
	EXPECT_EQ(names(), list{});

	/* One of an older copy of the post, before anything is asked for. */
	http.requests.clear();
	std::ofstream(dir / "facebook-42-shared-1.png") << "older";
	EXPECT_EQ(save().code(), errc::already_exists);
	EXPECT_TRUE(http.requests.empty());
	EXPECT_EQ(names(), list{ "facebook-42-shared-1.png" });
}

TEST_F(save_test, overwrites_only_when_told)
{
	std::ofstream(dir / "facebook-42-1.png") << "older";
	EXPECT_EQ(save().code(), errc::already_exists);
	EXPECT_TRUE(http.requests.empty());
	EXPECT_EQ(names(), (list{ "facebook-42-1.png" }));
	EXPECT_EQ(content("facebook-42-1.png"), "older");

	fs::remove(dir / "facebook-42-1.png");
	std::ofstream(dir / "facebook-42.txt") << "older";
	options.overwrite = true;
	EXPECT_FALSE(save());
	EXPECT_EQ(content("facebook-42.txt"), p.text + "\n");
}

TEST_F(save_test, other_posts_are_not_in_the_way)
{
	std::ofstream(dir / "facebook-421.txt") << "x";
	std::ofstream(dir / "facebook-42-x.txt") << "x";
	std::ofstream(dir / "facebook-42") << "x";
	EXPECT_FALSE(save());
	EXPECT_EQ(names().size(), 7u);
}

TEST_F(save_test, a_failure_leaves_nothing_behind)
{
	add("");
	p.media.back().url = kCdn + "page";
	http.on(kCdn + "page", { 200, "<!DOCTYPE html><html>an error page", {}, {} });
	EXPECT_EQ(save().code(), errc::layout_changed);
	EXPECT_EQ(names(), list{});

	p.media.back().url = kCdn + "sound";
	http.on(kCdn + "sound", { 200, "ID3 and sound that nobody asked for",
				  {}, {} });
	EXPECT_EQ(save().code(), errc::layout_changed);
	EXPECT_EQ(names(), list{});

	p.media.back().url = kCdn + "expired";
	http.on(kCdn + "expired", { 403, "URL signature expired", {}, {} });
	EXPECT_EQ(save().code(), errc::http_status);
	EXPECT_EQ(names(), list{});

	p.media.back().url = kCdn + "cut";
	http.on(kCdn + "cut",
		{ 200, kJpeg, {}, error(errc::network_failed, "cut") });
	EXPECT_EQ(save().code(), errc::network_failed);
	EXPECT_EQ(names(), list{});
}

TEST_F(save_test, joins_picture_and_sound_or_leaves_nothing)
{
	const std::string dash("\0\0\0\x18" "ftypisom........", 20);

	p.media.pop_back();
	p.media[0].type = media_type::video;
	p.media[0].url = kCdn + "picture";
	p.media[0].sound_url = kCdn + "sound";
	http.on(kCdn + "picture", { 200, dash, {}, {} });
	http.on(kCdn + "sound", { 200, dash, {}, {} });
	EXPECT_EQ(save().code(), errc::layout_changed) << "no such files";
	EXPECT_EQ(http.requests.size(), 2u);
	EXPECT_EQ(names(), list{});

	p.media[0].sound_url = "https://evil.example/sound";
	EXPECT_EQ(save().code(), errc::refused_host);
	EXPECT_EQ(names(), list{});
}

TEST_F(save_test, asks_only_the_platforms_servers)
{
	p.media[1].url = "https://10.0.0.1/secret";
	EXPECT_EQ(save().code(), errc::refused_host);
	http.redirect(kCdn + "r", "https://evil.example/");
	p.media[1].url = kCdn + "r";
	EXPECT_EQ(save().code(), errc::refused_host);
	EXPECT_EQ(names(), list{});
}

TEST_F(save_test, no_id_becomes_a_path)
{
	const std::string kIds[] = { "", "../x", "a/b", ".", "a b",
				     std::string("a\0b", 3),
				     std::string(129, 'a') };

	for (const std::string &id : kIds) {
		p.id = id;
		EXPECT_EQ(save().code(), errc::invalid_argument) << id;
	}
	p.id = "42";
	p.platform = platform_id::unknown;
	EXPECT_EQ(save().code(), errc::invalid_argument);
	EXPECT_EQ(names(), list{});
}

TEST_F(save_test, reports_a_directory_that_is_missing)
{
	const fs::path real = dir;

	dir /= "nowhere";
	EXPECT_EQ(save().code(), errc::io_failed);
	EXPECT_FALSE(fs::exists(dir));
	EXPECT_TRUE(http.requests.empty());
	dir = real;
}

TEST(json_writer, writes_valid_json_from_anything)
{
	EXPECT_EQ(json_quote("a\"\\\n\t\x7f/"), "\"a\\\"\\\\\\n\\u0009\x7f/\"");
	EXPECT_EQ(json_quote("\xc3\xa9\xf0\x9f\x98\xb3"),
		  "\"\xc3\xa9\xf0\x9f\x98\xb3\"");
	for (int a = 0; a < 256; a++) {
		for (int b = 0; b < 256; b++) {
			const std::string s = { static_cast<char>(a),
						static_cast<char>(b),
						static_cast<char>(0x80), 'x' };
			json_document doc;

			ASSERT_TRUE(doc.parse(json_quote(s))) << a << " " << b;
		}
	}
}
