// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The yt-dlp that is installed, or that LIBSOCIAL_TEST_YTDLP names, with a
 * server on the loopback interface in the place of YouTube's: whether it
 * understands what it is told, and says what the library expects. YouTube
 * itself is not asked, since the description of the video is given.
 */
#include <libsocial/libsocial.hpp>

#include "http_server.hpp"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>

using namespace libsocial;
namespace fs = std::filesystem;

static const std::string kVideo = "https://www.youtube.com/watch?v=ExampleVid1";

static std::string format(const std::string &id, const std::string &fields,
			  const std::string &address)
{
	return "{\"format_id\": \"" + id + "\", " + fields + ", \"protocol\": "
		"\"http\", \"url\": \"" + address + "\"}";
}

namespace {

class real_ytdlp : public testing::Test {
protected:
	void SetUp(void) override
	{
		const char *path = std::getenv("LIBSOCIAL_TEST_YTDLP");
		std::string t = (fs::temp_directory_path() /
				 "libsocial-real-XXXXXX").string();

		options.ytdlp.enabled = true;
		if (path && *path)
			options.ytdlp.path = path;
		if (error e = ytdlp_version(options.ytdlp, &version))
			GTEST_SKIP() << e.message();
		ASSERT_NE(mkdtemp(t.data()), nullptr);
		dir = t;
		fs::create_directory(dir / "out 100%");
		describe("/file.mp4");
		options.ytdlp.arguments = { "--load-info-json",
					    (dir / "info").string() };
	}

	void TearDown(void) override
	{
		if (!dir.empty())
			fs::remove_all(dir);
	}

	void describe(const std::string &file)
	{
		std::ofstream(dir / "info")
			<< "{\"id\": \"ExampleVid1\", \"title\": \"A title\", "
			   "\"description\": \"A text\", \"extractor\": "
			   "\"youtube\", \"extractor_key\": \"Youtube\", "
			   "\"webpage_url\": \"" << kVideo << "\", "
			   "\"timestamp\": 1700000000, \"formats\": ["
			<< format("18", "\"ext\": \"mp4\", \"vcodec\": "
				  "\"avc1.42001E\", \"acodec\": \"mp4a.40.2\", "
				  "\"width\": 640, \"height\": 360",
				  server.url(file)) << ", "
			<< format("137", "\"ext\": \"mp4\", \"vcodec\": "
				  "\"avc1.640028\", \"acodec\": \"none\", "
				  "\"width\": 1920, \"height\": 1080",
				  server.url("/picture")) << ", "
			<< format("140", "\"ext\": \"m4a\", \"vcodec\": "
				  "\"none\", \"acodec\": \"mp4a.40.2\"",
				  server.url("/sound")) << "]}";
	}

	/* The start of an MP4 file, and enough to be taken for one. */
	const std::string	content =
		std::string("\0\0\0\x18" "ftypisom\0\0\2\0isommp42", 24) +
		std::string(300000, 'x');
	http_server		server{[this](const std::string &req, int fd) {
		const bool there = req.compare(0, 14, "GET /file.mp4 ") == 0;

		http_server::send_all(fd, there ?
			"HTTP/1.1 200 OK\r\nConnection: close\r\n"
			"Content-Length: " + std::to_string(content.size()) +
			"\r\n\r\n" + content :
			"HTTP/1.1 403 Forbidden\r\nConnection: close\r\n"
			"Content-Length: 0\r\n\r\n");
		return false;
	}};
	client_options		options;
	std::string		version;
	fs::path		dir;
	post			got;
};

} /* namespace */

TEST_F(real_ytdlp, describes_and_downloads_a_video)
{
	const std::string out = (dir / "out 100%").string();
	saved_files files;

	/* The one with both, whether there is an ffmpeg here or not. */
	options.ytdlp.format = "18";

	client c(options);
	error e = c.fetch(kVideo, &got);

	ASSERT_FALSE(e) << version << ": " << e.message();
	EXPECT_EQ(got.title, "A title");
	EXPECT_EQ(got.text, "A text");
	EXPECT_EQ(got.created_at, 1700000000);
	ASSERT_EQ(got.media.size(), 1u);
	EXPECT_EQ(got.media[0].url, server.url("/file.mp4"));
	EXPECT_EQ(got.media[0].width, 640);

	e = c.save(got, out, {}, &files);
	ASSERT_FALSE(e) << version << ": " << e.message();
	EXPECT_EQ(files.media, std::vector<std::string>{
		out + "/youtube-ExampleVid1-1.mp4" });
	EXPECT_EQ(fs::file_size(files.media[0]), content.size());
	EXPECT_EQ(std::distance(fs::directory_iterator(out), {}), 3);
}

TEST_F(real_ytdlp, names_picture_and_sound_apart)
{
	options.ytdlp.format = "137+140";

	const error e = client(options).fetch(kVideo, &got);

	ASSERT_FALSE(e) << version << ": " << e.message();
	EXPECT_EQ(got.media[0].url, server.url("/picture"));
	EXPECT_EQ(got.media[0].sound_url, server.url("/sound"));
	EXPECT_EQ(got.media[0].height, 1080);

	options.ytdlp.format = "ba";
	EXPECT_FALSE(client(options).fetch(kVideo, &got));
	EXPECT_EQ(got.media[0].type, media_type::audio);
	EXPECT_EQ(got.media[0].url, server.url("/sound"));
}

TEST_F(real_ytdlp, says_why_it_fails)
{
	const std::string out = (dir / "out 100%").string();

	options.ytdlp.format = "18";
	options.max_media_size = 1000;

	client c(options);

	ASSERT_FALSE(c.fetch(kVideo, &got));
	EXPECT_EQ(c.save(got, out).code(), errc::too_large);
	EXPECT_TRUE(fs::is_empty(out));

	options.ytdlp.format = "999";
	EXPECT_EQ(client(options).fetch(kVideo, &got).code(),
		  errc::program_failed);
	options.ytdlp.arguments = { "--no-such-option" };
	EXPECT_EQ(client(options).fetch(kVideo, &got).code(),
		  errc::invalid_argument);
	EXPECT_EQ(server.connections(), 1) << "asked for what was too large";
}
