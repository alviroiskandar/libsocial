// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Fetches the posts described in the file LIBSOCIAL_LIVE_POSTS from the
 * platforms (docs/development.md, Live tests).
 */
#include <libsocial/libsocial.hpp>
#include <libsocial/util/file_type.hpp>
#include <libsocial/util/json.hpp>

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>

using namespace libsocial;
namespace fs = std::filesystem;

static std::string read_file(const std::string &path)
{
	std::ifstream in(path, std::ios::binary);

	return std::string(std::istreambuf_iterator<char>(in), {});
}

/* "3000x4000" of a JPEG file, or nothing. */
static std::string jpeg_size(const std::string &f)
{
	const auto word = [&](std::size_t i) {
		return static_cast<unsigned char>(f[i]) * 256 +
		       static_cast<unsigned char>(f[i + 1]);
	};
	std::size_t at = 2;

	while (at + 9 < f.size() && f[at] == '\xff') {
		const unsigned char marker =
			static_cast<unsigned char>(f[at + 1]);

		if (marker >= 0xc0 && marker <= 0xc2)
			return std::to_string(word(at + 7)) + "x" +
			       std::to_string(word(at + 5));
		at += 2 + static_cast<std::size_t>(word(at + 2));
	}
	return "";
}

static void check_file(const std::string &file, const json_object &want)
{
	const file_type *type = detect_file_type(file);
	std::int64_t width, height;

	ASSERT_NE(type, nullptr);
	EXPECT_EQ(type->mime_type, json_string(want, "/mime_type"));
	if (json_get(want, "/width", &width) &&
	    json_get(want, "/height", &height)) {
		EXPECT_EQ(jpeg_size(file), std::to_string(width) + "x" +
			  std::to_string(height));
	}
}

/* The size of a video is known only when it was taken from a manifest. */
static void check_video(const std::string &file, const media_item &got,
			const json_object &want)
{
	std::int64_t width, height;

	EXPECT_NE(file.find("vide"), std::string::npos);
	EXPECT_NE(file.find("soun"), std::string::npos);
	if (json_get(want, "/width", &width) &&
	    json_get(want, "/height", &height)) {
		EXPECT_EQ(got.width, width);
		EXPECT_EQ(got.height, height);
		EXPECT_NE(got.sound_url, "");
	}
}

static void check_shared(const post &p, const json_object &want)
{
	json_object shared;
	json_array media;

	if (!json_get(want, "/shared", &shared)) {
		EXPECT_EQ(p.shared, nullptr);
		return;
	}
	ASSERT_NE(p.shared, nullptr);
	ASSERT_TRUE(json_get(shared, "/media", &media));
	EXPECT_EQ(p.shared->id, json_string(shared, "/id"));
	EXPECT_EQ(p.shared->text, json_string(shared, "/text"));
	EXPECT_EQ(p.shared->media.size(), media.size());
	EXPECT_GT(p.shared->created_at, 0);
	EXPECT_NE(p.shared->author.name, p.author.name);
}

/* The client for a post of a platform that needs yt-dlp. */
static client make_ytdlp_client(const json_object &o, bool large)
{
	client_options options;
	ytdlp_options &y = options.ytdlp;
	json_array arguments;

	options.largest_video = large;
	y.enabled = true;
	if (!json_string(o, "/path").empty())
		y.path = json_string(o, "/path");
	y.format = json_string(o, "/format");
	y.cookies = json_string(o, "/cookies");
	y.proxy = json_string(o, "/proxy");
	y.js_runtime = json_string(o, "/js_runtime");
	y.ffmpeg = json_string(o, "/ffmpeg");
	y.log = [](const std::string &line) { std::cerr << line << "\n"; };
	if (json_get(o, "/arguments", &arguments)) {
		for (const auto &a : arguments) {
			std::string_view s;

			if (a.get(s) == simdjson::SUCCESS)
				y.arguments.push_back(std::string(s));
		}
	}
	return client(options);
}

static void check_post(client *ordinary, client *largest, client *naming,
		       const json_object &want,
		       const fs::path &directory)
{
	std::vector<std::string> first;
	bool complete = true, large = false;
	json_array links, media;

	if (want.at_pointer("/complete").get(complete) != simdjson::SUCCESS)
		complete = true;
	if (want.at_pointer("/largest_video").get(large) != simdjson::SUCCESS)
		large = false;

	const std::string username = json_string(want, "/username");
	client *c = large ? largest :
		    username.empty() ? ordinary : naming;
	json_object ytdlp;
	client apart;

	if (json_get(want, "/ytdlp", &ytdlp)) {
		apart = make_ytdlp_client(ytdlp, large);
		c = &apart;
	}
	ASSERT_TRUE(json_get(want, "/links", &links));
	ASSERT_TRUE(json_get(want, "/media", &media));
	for (const auto &l : links) {
		std::string_view link;
		std::vector<std::string> files;
		save_options options;
		saved_files saved;
		post p;

		ASSERT_EQ(l.get(link), simdjson::SUCCESS);
		SCOPED_TRACE(std::string(link));
		std::this_thread::sleep_for(std::chrono::seconds(1));

		const error e = c->fetch(std::string(link), &p);

		ASSERT_FALSE(e) << errc_name(e.code()) << ": " << e.message();
		EXPECT_EQ(p.id, json_string(want, "/id"));
		EXPECT_EQ(p.title, json_string(want, "/title"));
		EXPECT_EQ(p.text, json_string(want, "/text"));
		EXPECT_EQ(p.complete, complete) << p.missing;
		EXPECT_GT(p.created_at, 0);
		EXPECT_NE(p.author.username + p.author.name, "");
		if (!username.empty()) {
			EXPECT_EQ(p.author.username, username);
		}
		ASSERT_EQ(p.media.size(), media.size());
		check_shared(p, want);

		options.overwrite = true;

		const error s = c->save(p, directory.string(), options,
					&saved);

		ASSERT_FALSE(s) << errc_name(s.code()) << ": " << s.message();
		for (std::size_t i = 0; i < saved.media.size(); i++) {
			json_object m;

			files.push_back(read_file(saved.media[i]));
			ASSERT_EQ(media.at(i).get(m), simdjson::SUCCESS);
			if (p.media[i].type == media_type::photo)
				check_file(files.back(), m);
			else
				check_video(files.back(), p.media[i], m);
		}
		if (first.empty())
			first = files;
		EXPECT_TRUE(files == first) << "not the files of another link";
	}
}

TEST(live, posts_are_as_described)
{
	const char *path = std::getenv("LIBSOCIAL_LIVE_POSTS");
	std::string dir = (fs::temp_directory_path() /
			   "libsocial-live-XXXXXX").string();
	json_document doc;
	json_object root;
	json_array posts;
	client_options options, names;
	client c;

	if (!path || !*path)
		GTEST_SKIP() << "LIBSOCIAL_LIVE_POSTS is not set";
	ASSERT_TRUE(doc.parse("{\"posts\":" + read_file(path) + "}")) << path;
	ASSERT_TRUE(doc.find([](const json_object &) { return true; }, &root));
	ASSERT_TRUE(json_get(root, "/posts", &posts));
	ASSERT_NE(mkdtemp(dir.data()), nullptr);
	options.largest_video = true;

	names.find_username = true;

	client large(options), naming(names);

	for (const auto &e : posts) {
		json_object want;

		ASSERT_EQ(e.get(want), simdjson::SUCCESS);
		check_post(&c, &large, &naming, want, dir);
	}
	fs::remove_all(dir);
}
