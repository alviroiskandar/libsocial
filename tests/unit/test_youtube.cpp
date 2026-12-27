// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The fixtures have the structure of what yt-dlp prints, with made-up
 * names, IDs and texts.
 */
#include <libsocial/platform/platform.hpp>
#include <libsocial/util/json.hpp>

#include "../support/fake_ytdlp.hpp"
#include "../support/fixture.hpp"

#include <gtest/gtest.h>

#include <algorithm>

using namespace libsocial;
namespace fs = std::filesystem;
using list = std::vector<std::string>;

static const std::string kSite = "https://www.youtube.com/";
static const std::string kVideo = kSite + "watch?v=ExampleVid1";
static const std::string kMp4("\0\0\0\x18" "ftypisom........", 20);

/* What follows an option among the arguments. */
static std::string after(const list &all, const std::string &option)
{
	const auto at = std::find(all.begin(), all.end(), option);

	return at == all.end() || at + 1 == all.end() ? "" : *(at + 1);
}

static bool has(const list &all, const std::string &one)
{
	return std::find(all.begin(), all.end(), one) != all.end();
}

namespace {

class youtube_test : public testing::Test {
protected:
	void SetUp(void) override
	{
		std::string t = (fs::temp_directory_path() /
				 "libsocial-youtube-XXXXXX").string();

		ASSERT_NE(mkdtemp(t.data()), nullptr);
		/* A name that yt-dlp would take for a field. */
		dir = fs::path(t) / "%(id)s 100%";
		fs::create_directory(dir);
		options.ytdlp = fake.options();
	}

	void TearDown(void) override { fs::remove_all(dir.parent_path()); }

	void answers(const std::string &name)
	{
		fake.put("info", fixture("youtube/" + name));
		fake.does("cat \"$FAKE_DIR/info\"");
	}

	/* Writes a file as yt-dlp does and names it. */
	void downloads(const std::string &content, const std::string &ext)
	{
		fake.put("media", content);
		fake.does("[ -z \"$info\" ] || "
			  "cp \"$info\" \"$FAKE_DIR/given\"\n"
			  "f=$(printf '%s' \"$output\" | sed -e 's/%%/%/g' "
			  "-e 's/%(ext)s$/" + ext + "/')\n"
			  "cp \"$FAKE_DIR/media\" \"$f\"\n"
			  "echo x >\"${f%.*}.en.vtt\"\n"
			  "echo \"[download] Destination: $f\"\n"
			  "echo \"$f\"\n");
	}

	/* A client, since save() uses what fetch() was told. */
	error fetch(const std::string &link = kVideo)
	{
		c = client(options);
		return c.fetch(link, &got);
	}

	list names(void) const
	{
		list out;

		for (const auto &e : fs::directory_iterator(dir))
			out.push_back(e.path().filename().string());
		std::sort(out.begin(), out.end());
		return out;
	}

	fake_ytdlp	fake;
	client_options	options;
	client		c;
	post		got;
	fs::path	dir;
};

} /* namespace */

TEST_F(youtube_test, takes_every_form_of_link)
{
	const client with(options);

	answers("single.json");
	for (const char *link : {
			"https://www.youtube.com/watch?v=ExampleVid1&t=5s",
			"https://m.youtube.com/watch?app=desktop&v=ExampleVid1",
			"http://youtube.com/watch?v=ExampleVid1#x",
			"https://music.youtube.com/watch?v=ExampleVid1&list=x",
			"https://youtu.be/ExampleVid1?si=mark",
			"https://www.youtube.com/shorts/ExampleVid1?feature=x",
			"https://www.youtube.com/live/ExampleVid1",
			"https://www.youtube.com/embed/ExampleVid1",
			"https://www.youtube-nocookie.com/embed/ExampleVid1",
			"https://www.youtube.com/v/ExampleVid1" }) {
		EXPECT_EQ(with.platform_of(link), platform_id::youtube) << link;
		EXPECT_FALSE(fetch(link)) << link;
		EXPECT_EQ(got.id, "ExampleVid1");
		EXPECT_EQ(got.source_url, link);
		/* Nothing else of the link gets there. */
		EXPECT_EQ(fake.arguments(fake.runs()).back(), kVideo);
	}

	for (const char *link : {
			"https://www.youtube.com/",
			"https://www.youtube.com/watch",
			"https://www.youtube.com/watch?v=short",
			"https://www.youtube.com/watch?v=ExampleVid12",
			"https://www.youtube.com/watch?v=Example%2FVi1",
			"https://www.youtube.com/watch?v=--exec=abcd%20",
			"https://www.youtube.com/@example.owner",
			"https://www.youtube.com/playlist?list=PLx",
			"https://www.youtube.com/channel/UCexample",
			"https://www.youtube.com/embed/videoseries?list=PLx",
			"https://www.youtube.com/embed/live_stream?channel=x",
			"https://www.youtube.com/post/UgkxExample",
			"https://youtu.be/ExampleVid1/x",
			"https://youtube.com.a.example/watch?v=ExampleVid1" })
		EXPECT_EQ(with.platform_of(link), platform_id::unknown) << link;
}

TEST_F(youtube_test, is_there_only_when_yt_dlp_is_allowed)
{
	const client without;

	EXPECT_STREQ(platform_name(platform_id::youtube), "youtube");
	EXPECT_EQ(platform_of(kVideo), platform_id::unknown);
	EXPECT_EQ(without.platform_of(kVideo), platform_id::unknown);
	EXPECT_EQ(without.platform_of("https://x.com/a/status/1"),
		  platform_id::x);

	options.ytdlp.enabled = false;
	EXPECT_EQ(fetch().code(), errc::unsupported_url);
	got.platform = platform_id::youtube;
	got.id = "ExampleVid1";
	EXPECT_EQ(c.save(got, dir.string()).code(), errc::invalid_argument);
	EXPECT_EQ(fake.runs(), 0);
}

TEST_F(youtube_test, reads_a_video_in_two_files)
{
	answers("joined.json");

	const error e = fetch();

	ASSERT_FALSE(e) << e.message();
	EXPECT_EQ(got.platform, platform_id::youtube);
	EXPECT_EQ(got.id, "ExampleVid1");
	EXPECT_EQ(got.url, kVideo);
	EXPECT_EQ(got.title, "A title \xe2\x80\x93 with a dash");
	EXPECT_EQ(got.text, "First line\n\nhttps://example.com/ and more");
	EXPECT_EQ(got.created_at, 1700000000);
	EXPECT_EQ(got.author.id, "UCexampleexampleexample1");
	EXPECT_EQ(got.author.username, "example.owner");
	EXPECT_EQ(got.author.name, "Example Owner");
	EXPECT_EQ(got.author.url, "https://www.youtube.com/@example.owner");
	EXPECT_TRUE(got.complete) << got.missing;
	ASSERT_EQ(got.media.size(), 1u);
	EXPECT_EQ(got.media[0].type, media_type::video);
	EXPECT_EQ(got.media[0].id, "ExampleVid1");
	EXPECT_EQ(got.media[0].width, 1080);
	EXPECT_EQ(got.media[0].height, 1920);
	EXPECT_NE(got.media[0].url.find("itag=137"), std::string::npos);
	EXPECT_NE(got.media[0].sound_url.find("itag=140"), std::string::npos);
}

TEST_F(youtube_test, reads_what_has_less)
{
	answers("single.json");
	EXPECT_FALSE(fetch());
	EXPECT_NE(got.media[0].url.find("itag=18"), std::string::npos);
	EXPECT_EQ(got.media[0].sound_url, "");

	answers("sound.json");
	EXPECT_FALSE(fetch());
	EXPECT_EQ(got.media[0].type, media_type::audio);
	EXPECT_EQ(got.media[0].width, 0);

	answers("bare.json");
	EXPECT_FALSE(fetch());
	EXPECT_EQ(got.author.username, "");
	EXPECT_EQ(got.author.name, "Example Owner");
	EXPECT_NE(got.author.url.find("/channel/"), std::string::npos);
	EXPECT_EQ(got.created_at, 0);
	EXPECT_FALSE(got.complete) << "it is still being processed";
}

TEST_F(youtube_test, tells_the_failures_apart)
{
	answers("live.json");
	EXPECT_EQ(fetch().code(), errc::unavailable);

	for (const char *out : { "", "null", "{}", "{\"id\": \"another\"}",
				 "{\"id\": \"ExampleVid1\"}" }) {
		fake.put("info", out);
		EXPECT_EQ(fetch().code(), errc::program_failed) << out;
	}
	fake.does("echo 'ERROR: [youtube] ExampleVid1: Sign in to confirm "
		  "you are not a bot.' >&2; exit 1");
	EXPECT_EQ(fetch().code(), errc::login_required);
	fake.does("exec sleep 60");
	options.ytdlp.timeout = std::chrono::milliseconds(200);
	EXPECT_EQ(fetch().code(), errc::timed_out);
	options.ytdlp.path = "/nowhere/yt-dlp";
	EXPECT_EQ(fetch().code(), errc::program_missing);
	EXPECT_TRUE(got.id.empty()) << "changed by a failure";
}

TEST_F(youtube_test, asks_for_what_the_options_say)
{
	answers("single.json");
	EXPECT_FALSE(fetch());

	list a = fake.arguments(1);

	EXPECT_EQ(a[0], "--ignore-config");
	EXPECT_EQ(after(a, "--format-sort").substr(0, 11), "vcodec:h264");
	EXPECT_EQ(after(a, "--merge-output-format"), "mp4/mkv");
	EXPECT_EQ(after(a, "--socket-timeout"), "30.000");
	EXPECT_TRUE(has(a, "--no-playlist"));
	EXPECT_FALSE(has(a, "--sleep-requests"));
	EXPECT_EQ(list(a.end() - 3, a.end()),
		  (list{ "--dump-single-json", "--", kVideo }));

	options.largest_video = true;
	options.stall_timeout = std::chrono::milliseconds(0);
	options.request_interval = std::chrono::milliseconds(50);
	options.ytdlp.arguments = { "--merge-output-format", "mkv", "--print",
				    "title" };
	fake.does("echo A title; cat \"$FAKE_DIR/info\"");
	EXPECT_FALSE(fetch());
	a = fake.arguments(2);
	EXPECT_FALSE(has(a, "--format-sort"));
	EXPECT_FALSE(has(a, "--socket-timeout"));
	EXPECT_EQ(after(a, "--sleep-requests"), "0.050");
	/* The program's come later, and win. */
	EXPECT_LT(std::find(a.begin(), a.end(), "mp4/mkv"),
		  std::find(a.begin(), a.end(), "mkv"));
	EXPECT_LT(std::find(a.begin(), a.end(), "mkv"),
		  std::find(a.begin(), a.end(), "--dump-single-json"));
}

TEST_F(youtube_test, saves_with_what_it_was_told_before)
{
	saved_files files;

	answers("joined.json");
	ASSERT_FALSE(fetch());
	downloads(kMp4, "mp4");

	const error e = c.save(got, dir.string(), {}, &files);

	ASSERT_FALSE(e) << e.message();
	EXPECT_EQ(names(), (list{ "youtube-ExampleVid1-1.mp4",
				  "youtube-ExampleVid1.json",
				  "youtube-ExampleVid1.txt" }));
	EXPECT_EQ(files.media, list{ (dir / "youtube-ExampleVid1-1.mp4")
				     .string() });

	const list a = fake.arguments(2);

	EXPECT_EQ(fake.get("given") + "\n", fixture("youtube/joined.json"));
	EXPECT_FALSE(has(a, "--")) << "asks YouTube once more";
	EXPECT_EQ(after(a, "--max-filesize"), "1073741824");
	/* The same choice of a file as before. */
	EXPECT_EQ(after(a, "--format-sort"),
		  after(fake.arguments(1), "--format-sort"));

	std::ifstream in(dir / "youtube-ExampleVid1.json");
	json_document doc;
	json_object o;

	ASSERT_TRUE(doc.parse(std::string(std::istreambuf_iterator<char>(in),
					  {})));
	ASSERT_TRUE(doc.find([](const json_object &) { return true; }, &o));
	EXPECT_EQ(json_string(o, "/title"), got.title);
	EXPECT_EQ(json_string(o, "/media/0/type"), "video");
	EXPECT_EQ(json_string(o, "/media/0/mime_type"), "video/mp4");
}

TEST_F(youtube_test, saves_a_post_of_another_client)
{
	answers("sound.json");
	ASSERT_FALSE(fetch());
	c = client(options);
	downloads("ID3 and some sound", "mp3");
	ASSERT_FALSE(c.save(got, dir.string()));
	EXPECT_EQ(names()[0], "youtube-ExampleVid1-1.mp3");
	EXPECT_EQ(fake.arguments(2).back(), kVideo);
	EXPECT_FALSE(has(fake.arguments(2), "--load-info-json"));

	got.media[0].id = "../../../x";
	EXPECT_EQ(c.save(got, dir.string(), { true }).code(),
		  errc::invalid_argument);
	EXPECT_EQ(fake.runs(), 2);
}

TEST_F(youtube_test, names_a_file_of_sound_for_what_it_is)
{
	/* YouTube's own files of sound have the marks of a video. */
	const std::string dash("\0\0\0\x18" "ftypdash........", 20);
	const std::string webm("\x1a\x45\xdf\xa3\1\x42\x82\x84webm....", 16);

	answers("sound.json");
	ASSERT_FALSE(fetch());
	downloads(dash, "m4a");
	ASSERT_FALSE(c.save(got, dir.string()));
	EXPECT_EQ(names()[0], "youtube-ExampleVid1-1.m4a");

	std::ifstream in(dir / "youtube-ExampleVid1.json");
	const std::string about(std::istreambuf_iterator<char>(in), {});

	EXPECT_NE(about.find("\"audio/mp4\""), std::string::npos) << about;
	EXPECT_NE(about.find("\"type\": \"audio\""), std::string::npos);

	fs::remove_all(dir);
	fs::create_directory(dir);
	downloads(webm, "webm");
	ASSERT_FALSE(c.save(got, dir.string()));
	EXPECT_EQ(names()[0], "youtube-ExampleVid1-1.webm");
	in = std::ifstream(dir / "youtube-ExampleVid1.json");
	EXPECT_NE(std::string(std::istreambuf_iterator<char>(in), {})
		  .find("\"audio/webm\""), std::string::npos);
}

TEST_F(youtube_test, asks_again_when_the_addresses_have_expired)
{
	answers("joined.json");
	ASSERT_FALSE(fetch());
	downloads(kMp4, "mp4");
	fake.put("rest", fake.get("script"));
	fake.does("if [ -n \"$info\" ]; then echo 'ERROR: unable to download "
		  "video data: HTTP Error 403: Forbidden' >&2; exit 1; fi\n"
		  ". \"$FAKE_DIR/rest\"");
	EXPECT_FALSE(c.save(got, dir.string()));
	EXPECT_EQ(fake.runs(), 3);
	EXPECT_EQ(fake.arguments(3).back(), kVideo);
	EXPECT_EQ(names().size(), 3u);
}

TEST_F(youtube_test, a_failure_leaves_nothing_behind)
{
	answers("single.json");
	ASSERT_FALSE(fetch());

	fake.does("echo '[download] File is larger than max-filesize "
		  "(3000032 bytes > 1000 bytes). Aborting.'");
	EXPECT_EQ(c.save(got, dir.string()).code(), errc::too_large);
	fake.does("exit 0");
	EXPECT_EQ(c.save(got, dir.string()).code(), errc::program_failed);
	downloads("<!DOCTYPE html>", "mp4");
	EXPECT_EQ(c.save(got, dir.string()).code(), errc::program_failed);
	/* A file elsewhere is none of ours. */
	fake.does("echo \"$(dirname \"$output\" | sed 's/%%/%/g')/media./../"
		  "../x\"");
	EXPECT_EQ(c.save(got, dir.string()).code(), errc::program_failed);
	EXPECT_EQ(names(), list{});

	/* One that grows past the limit without having said so. */
	options.max_media_size = 100000;
	answers("single.json");
	ASSERT_FALSE(fetch());
	fake.does("f=$(printf '%s' \"$output\" | sed -e 's/%%/%/g' "
		  "-e 's/%(ext)s$/mp4.part/')\n"
		  "while :; do head -c 50000 /dev/zero >>\"$f\"; sleep 0.05; "
		  "done");
	EXPECT_EQ(c.save(got, dir.string()).code(), errc::too_large);

	/* What the library itself puts there is no video. */
	fake.put("info", "{\"x\": \"" + std::string(200000, 'x') + "\", " +
		 fixture("youtube/single.json").substr(1));
	fake.does("cat \"$FAKE_DIR/info\"");
	ASSERT_FALSE(fetch());
	downloads(kMp4, "mp4");
	fake.does("sleep 0.5; " + fake.get("script"));
	EXPECT_FALSE(c.save(got, dir.string()));
	EXPECT_EQ(names().size(), 3u);
	fs::remove_all(dir);
	fs::create_directory(dir);

	/* And one that no longer grows. */
	options.ytdlp.timeout = std::chrono::milliseconds(500);
	answers("single.json");
	ASSERT_FALSE(fetch());
	fake.does("echo x >\"$(dirname \"$output\" | sed 's/%%/%/g')/a\"; "
		  "exec sleep 60");
	EXPECT_EQ(c.save(got, dir.string()).code(), errc::timed_out);
	EXPECT_EQ(names(), list{});
}
