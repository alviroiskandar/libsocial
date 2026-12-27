// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/capi.hpp>
#include <libsocial/ytdlp/ytdlp.hpp>

#include "../support/fake_ytdlp.hpp"

#include <gtest/gtest.h>

using namespace libsocial;
using list = std::vector<std::string>;

TEST(ytdlp, is_run_with_what_the_options_say)
{
	fake_ytdlp fake;
	ytdlp_options o = fake.options();
	ytdlp_result got;
	list lines;

	fake.does("echo out; echo 'WARNING: a' >&2; echo b >&2");
	EXPECT_FALSE(run_ytdlp(o, { "--list-formats", "--", "a b" }, &got));
	EXPECT_EQ(got.status, 0);
	EXPECT_EQ(got.output, "out\n");
	EXPECT_EQ(got.errors, "WARNING: a\nb\n");
	EXPECT_EQ(fake.arguments(1), (list{ "--ignore-config", "--color",
					    "never", "--list-formats", "--",
					    "a b" }));

	o.format = "ba";
	o.cookies = "c.txt";
	o.proxy = "socks5://127.0.0.1:1";
	o.js_runtime = "node";
	o.ffmpeg = "/f";
	o.cache_directory = "/c";
	o.use_config = true;
	o.arguments = { "--retries", "3" };
	o.log = [&](const std::string &line) { lines.push_back(line); };
	EXPECT_FALSE(run_ytdlp(o, { "x" }, nullptr));
	EXPECT_EQ(fake.arguments(2), (list{
		"--color", "never", "--format", "ba", "--cookies", "c.txt",
		"--js-runtimes", "node", "--ffmpeg-location", "/f",
		"--cache-dir", "/c", "--retries", "3", "x" }));
	EXPECT_EQ(lines, (list{ "WARNING: a", "b" }));

	/* Else what comes after would be taken for links. */
	o.arguments = { "--" };
	EXPECT_EQ(run_ytdlp(o, {}, nullptr).code(), errc::invalid_argument);
	EXPECT_EQ(fake.runs(), 2);
}

TEST(ytdlp, gets_the_environment_that_was_asked_for)
{
	fake_ytdlp fake;
	ytdlp_options o = fake.options();

	setenv("LIBSOCIAL_TEST_A", "1", 1);
	setenv("LIBSOCIAL_TEST_B", "2", 1);
	o.environment["LIBSOCIAL_TEST_C"] = "x = y";
	EXPECT_FALSE(run_ytdlp(o, {}, nullptr));
	EXPECT_TRUE(fake.had_variable(1, "LIBSOCIAL_TEST_A=1"));
	EXPECT_TRUE(fake.had_variable(1, "LIBSOCIAL_TEST_C=x = y"));

	o.unset_environment = { "LIBSOCIAL_TEST_A" };
	o.environment["LIBSOCIAL_TEST_B"] = "3";
	EXPECT_FALSE(run_ytdlp(o, {}, nullptr));
	EXPECT_FALSE(fake.had_variable(2, "LIBSOCIAL_TEST_A=1"));
	EXPECT_FALSE(fake.had_variable(2, "LIBSOCIAL_TEST_B=2"));
	EXPECT_TRUE(fake.had_variable(2, "LIBSOCIAL_TEST_B=3"));

	o.inherit_environment = false;
	o.environment.erase("LIBSOCIAL_TEST_B");
	EXPECT_FALSE(run_ytdlp(o, {}, nullptr));
	EXPECT_FALSE(fake.had_variable(3, "LIBSOCIAL_TEST_B=2"));
	EXPECT_TRUE(fake.had_variable(3, "LIBSOCIAL_TEST_C=x = y"));
	unsetenv("LIBSOCIAL_TEST_A");
	unsetenv("LIBSOCIAL_TEST_B");

	for (const char *name : { "", "A=B" }) {
		o.environment = {{ name, "x" }};
		EXPECT_EQ(run_ytdlp(o, {}, nullptr).code(),
			  errc::invalid_argument);
	}
}

/* Everybody on the machine can read the arguments of a program. */
TEST(ytdlp, gets_the_proxy_where_others_cannot_see_it)
{
	const std::string proxy = "socks5h://user:secret@192.0.2.1:9";
	fake_ytdlp fake;
	ytdlp_options o = fake.options();

	setenv("NO_PROXY", "*", 1);
	setenv("HTTPS_PROXY", "http://192.0.2.2:1", 1);
	o.proxy = proxy;
	o.environment["https_proxy"] = "http://192.0.2.3:1";
	EXPECT_FALSE(run_ytdlp(o, {}, nullptr));
	for (const std::string &a : fake.arguments(1))
		EXPECT_EQ(a.find("secret"), std::string::npos) << a;
	for (const char *name : { "http_proxy", "https_proxy", "all_proxy" })
		EXPECT_TRUE(fake.had_variable(1, name + ("=" + proxy)));
	EXPECT_FALSE(fake.had_variable(1, "NO_PROXY=*"));
	EXPECT_FALSE(fake.had_variable(1, "HTTPS_PROXY=http://192.0.2.2:1"));

	/* Without the option it is the environment's own. */
	o.proxy = "";
	o.environment.erase("https_proxy");
	EXPECT_FALSE(run_ytdlp(o, {}, nullptr));
	EXPECT_TRUE(fake.had_variable(2, "NO_PROXY=*"));
	EXPECT_TRUE(fake.had_variable(2, "HTTPS_PROXY=http://192.0.2.2:1"));
	unsetenv("NO_PROXY");
	unsetenv("HTTPS_PROXY");
}

TEST(ytdlp, tells_its_version_or_why_not)
{
	fake_ytdlp fake;
	ytdlp_options o = fake.options();
	std::string version = "before";

	fake.does("echo 2026.12.12");
	EXPECT_FALSE(ytdlp_version(o, &version));
	EXPECT_EQ(version, "2026.12.12");
	EXPECT_EQ(fake.arguments(1).back(), "--version");

	fake.does("echo Usage; echo something else");
	EXPECT_EQ(ytdlp_version(o, &version).code(), errc::program_failed);
	o.path = "/nowhere/yt-dlp";
	EXPECT_EQ(ytdlp_version(o, &version).code(), errc::program_missing);
	EXPECT_EQ(version, "2026.12.12");
	EXPECT_EQ(ytdlp_version(o, nullptr).code(), errc::invalid_argument);
}

TEST(ytdlp, gives_its_failures_and_what_came_before)
{
	fake_ytdlp fake;
	ytdlp_options o = fake.options();
	ytdlp_result got;

	fake.does("echo some; echo 'WARNING: x' >&2; "
		  "echo 'ERROR: [youtube] a: Private video' >&2; exit 1");
	EXPECT_EQ(run_ytdlp(o, {}, &got).code(), errc::unavailable);
	EXPECT_EQ(got.status, 1);
	EXPECT_EQ(got.output, "some\n");

	fake.does("exec sleep 60");
	o.timeout = std::chrono::milliseconds(200);
	EXPECT_EQ(run_ytdlp(o, {}, &got).code(), errc::timed_out);
	EXPECT_EQ(got.status, -1);
}

TEST(ytdlp, tells_failures_apart)
{
	const struct {
		const char	*said;
		errc		code;
		const char	*message;
	} kCases[] = {
		{ "ERROR: [youtube] a: Sign in to confirm you\xe2\x80\x99re "
		  "not a bot. Use --cookies-from-browser or --cookies for",
		  errc::login_required,
		  "yt-dlp: [youtube] a: Sign in to confirm you\xe2\x80\x99re "
		  "not a bot." },
		{ "ERROR: [youtube] a: Private video. Sign in if you've been "
		  "granted access to this video", errc::unavailable, nullptr },
		{ "ERROR: [youtube] a: Video unavailable. This video has been "
		  "removed by the uploader", errc::unavailable, nullptr },
		{ "ERROR: [youtube] a: This live stream recording is not "
		  "available.", errc::unavailable, nullptr },
		{ "ERROR: [youtube] a: Sign in to confirm your age. This "
		  "video may be inappropriate for some users.",
		  errc::login_required, nullptr },
		{ "ERROR: [youtube] a: This content isn't available, try "
		  "again later. The current session has been rate-limited by "
		  "YouTube for up to an hour.", errc::rate_limited, nullptr },
		{ "ERROR: [youtube] a: Unable to download API page: HTTP "
		  "Error 429: Too Many Requests", errc::rate_limited, nullptr },
		{ "ERROR: [youtube] a: Unable to download API page: HTTP "
		  "Error 500: Oops", errc::http_status, nullptr },
		{ "ERROR: [youtube] a: Unable to download API page: "
		  "('Connection to www.youtube.com timed out",
		  errc::timed_out, nullptr },
		{ "ERROR: [youtube] a: Requested format is not available. Use "
		  "--list-formats for a list", errc::program_failed, nullptr },
		{ "ERROR: [youtube] a: Unable to extract x; please report this "
		  "issue on  https://github.com/yt-dlp/yt-dlp/issues",
		  errc::layout_changed, nullptr },
		{ "\nUsage: yt-dlp [OPTIONS] URL [URL...]\n\nyt-dlp: error: no "
		  "such option: --nonsense\n", errc::invalid_argument,
		  "yt-dlp: no such option: --nonsense" },
		{ "Traceback (most recent call last):\n  File \"x\"\n"
		  "ImportError: You are using an unsupported version of "
		  "Python\n",
		  errc::program_failed, "yt-dlp failed: ImportError: You are "
		  "using an unsupported version of Python" },
		{ "", errc::program_failed,
		  "yt-dlp failed: it does not say why" },
		/* After a second try, it is the last that counts. */
		{ "ERROR: one\nWARNING: trying again\n"
		  "ERROR: Video unavailable\n",
		  errc::unavailable, "yt-dlp: Video unavailable" },
	};

	for (const auto &c : kCases) {
		const error e = ytdlp_failure(c.said);

		EXPECT_EQ(e.code(), c.code) << c.said;
		if (c.message) {
			EXPECT_EQ(e.message(), c.message);
		}
	}
}

TEST(ytdlp, can_be_set_up_from_c)
{
	fake_ytdlp fake;
	libsocial_client c;
	libsocial_ytdlp_result *result = nullptr;
	const char *version = nullptr;
	const char *const arguments[] = { "one", "two", nullptr };
	std::string said;
	std::size_t size = 0;

	const char *link = "https://youtu.be/ExampleVid1";

	EXPECT_EQ(libsocial_has_ytdlp(), 1);
	EXPECT_EQ(libsocial_client_platform_of(&c, link),
		  LIBSOCIAL_PLATFORM_UNKNOWN);
	EXPECT_EQ(libsocial_client_set_ytdlp(&c, 1), 0);
	EXPECT_EQ(libsocial_client_platform_of(&c, link),
		  LIBSOCIAL_PLATFORM_YOUTUBE);
	EXPECT_EQ(libsocial_platform_of(link), LIBSOCIAL_PLATFORM_UNKNOWN);
	EXPECT_EQ(libsocial_client_set_ytdlp_path(&c, LIBSOCIAL_FAKE_YTDLP), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_format(&c, "f"), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_cookies(&c, "c"), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_proxy(&c, "p"), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_js_runtime(&c, "j"), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_ffmpeg(&c, "g"), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_cache_directory(&c, "d"), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_use_config(&c, 1), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_timeout(&c, 5000), 0);
	EXPECT_EQ(libsocial_client_add_ytdlp_argument(&c, "gone"), 0);
	EXPECT_EQ(libsocial_client_clear_ytdlp_arguments(&c), 0);
	EXPECT_EQ(libsocial_client_add_ytdlp_argument(&c, "--quiet"), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_env(
			  &c, "FAKE_DIR", fake.options().environment
			  .at("FAKE_DIR").c_str()), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_env(&c, "A", "1"), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_env(&c, "A", nullptr), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_log(&c, [](void *arg,
							const char *line) {
		*static_cast<std::string *>(arg) += line;
	}, &said), 0);
	EXPECT_TRUE(c.options.ytdlp.enabled);
	EXPECT_EQ(c.options.ytdlp.timeout, std::chrono::milliseconds(5000));

	fake.does("printf 'a\\000b'; echo word >&2");
	ASSERT_EQ(libsocial_ytdlp_run(&c, arguments, &result), 0);
	ASSERT_NE(result, nullptr);
	EXPECT_EQ(libsocial_ytdlp_result_status(result), 0);
	EXPECT_EQ(std::string(libsocial_ytdlp_result_output(result, &size), 3),
		  std::string("a\0b", 3));
	EXPECT_EQ(size, 3u);
	EXPECT_STREQ(libsocial_ytdlp_result_errors(result), "word\n");
	EXPECT_EQ(said, "word");
	libsocial_ytdlp_result_free(result);
	EXPECT_EQ(fake.arguments(1), (list{
		"--color", "never", "--format", "f", "--cookies", "c",
		"--js-runtimes", "j", "--ffmpeg-location", "g", "--cache-dir",
		"d", "--quiet", "one", "two" }));
	EXPECT_TRUE(fake.had_variable(1, "https_proxy=p"));

	/* A failure has a result as well, unless there was none. */
	fake.does("echo 'ERROR: Video unavailable' >&2; exit 1");
	EXPECT_EQ(libsocial_ytdlp_run(&c, arguments, &result),
		  LIBSOCIAL_ERR_UNAVAILABLE);
	ASSERT_NE(result, nullptr);
	EXPECT_EQ(libsocial_ytdlp_result_status(result), 1);
	libsocial_ytdlp_result_free(result);
	EXPECT_STREQ(libsocial_client_error(&c), "yt-dlp: Video unavailable");

	fake.does("echo 1.2");
	EXPECT_EQ(libsocial_ytdlp_version(&c, &version), 0);
	EXPECT_STREQ(version, "1.2");
	EXPECT_EQ(libsocial_client_set_ytdlp_inherit_env(&c, 0), 0);
	EXPECT_FALSE(c.options.ytdlp.inherit_environment);

	EXPECT_EQ(libsocial_client_set_ytdlp_path(&c, "/nowhere"), 0);
	EXPECT_EQ(libsocial_ytdlp_run(&c, arguments, &result),
		  LIBSOCIAL_ERR_PROGRAM_MISSING);
	EXPECT_EQ(result, nullptr);
	EXPECT_EQ(libsocial_ytdlp_version(&c, &version),
		  LIBSOCIAL_ERR_PROGRAM_MISSING);
	EXPECT_STREQ(version, "");

	/* NULL brings each default back. */
	EXPECT_EQ(libsocial_client_set_ytdlp_path(&c, nullptr), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_format(&c, nullptr), 0);
	EXPECT_EQ(libsocial_client_set_ytdlp_log(&c, nullptr, nullptr), 0);
	EXPECT_EQ(c.options.ytdlp.path, "yt-dlp");
	EXPECT_EQ(c.options.ytdlp.format, "");
	EXPECT_FALSE(c.options.ytdlp.log);

	EXPECT_EQ(libsocial_client_add_ytdlp_argument(&c, nullptr),
		  LIBSOCIAL_ERR_INVALID_ARGUMENT);
	EXPECT_EQ(libsocial_client_set_ytdlp_env(&c, nullptr, "x"),
		  LIBSOCIAL_ERR_INVALID_ARGUMENT);
	EXPECT_EQ(libsocial_ytdlp_version(&c, nullptr),
		  LIBSOCIAL_ERR_INVALID_ARGUMENT);
	EXPECT_EQ(libsocial_ytdlp_run(&c, nullptr, nullptr),
		  LIBSOCIAL_ERR_INVALID_ARGUMENT);
	libsocial_ytdlp_result_free(nullptr);
}
