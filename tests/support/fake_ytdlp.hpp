// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * A program in the place of yt-dlp that does what a test tells it to, and
 * remembers what it was asked.
 */
#ifndef LIBSOCIAL__TESTS__FAKE_YTDLP__HPP
#define LIBSOCIAL__TESTS__FAKE_YTDLP__HPP

#include <libsocial/ytdlp.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

class fake_ytdlp {
public:
	fake_ytdlp(void)
	{
		std::string t = (std::filesystem::temp_directory_path() /
				 "libsocial-ytdlp-XXXXXX").string();

		if (!mkdtemp(t.data()))
			throw std::runtime_error("no temporary directory");
		dir_ = t;
		does("exit 0");
	}

	~fake_ytdlp(void)
	{
		std::error_code ignored;

		std::filesystem::remove_all(dir_, ignored);
	}

	fake_ytdlp(const fake_ytdlp &) = delete;
	fake_ytdlp &operator=(const fake_ytdlp &) = delete;

	/* Lines of the shell. */
	void does(const std::string &script) { put("script", script); }

	/* A file that the script can name as "$FAKE_DIR/<name>". */
	void put(const std::string &name, const std::string &content)
	{
		std::ofstream(dir_ / name, std::ios::binary) << content;
	}

	std::string get(const std::string &name) const
	{
		std::ifstream in(dir_ / name, std::ios::binary);

		return std::string(std::istreambuf_iterator<char>(in), {});
	}

	int runs(void) const
	{
		int n = 0;

		while (std::filesystem::exists(dir_ / ("args" +
						       std::to_string(n + 1))))
			n++;
		return n;
	}

	/* What a run was given, counted from 1. */
	std::vector<std::string> arguments(int run) const
	{
		std::ifstream in(dir_ / ("args" + std::to_string(run)));
		std::vector<std::string> out;
		std::string line;

		while (std::getline(in, line))
			out.push_back(line);
		return out;
	}

	bool had_variable(int run, const std::string &variable) const
	{
		return ("\n" + get("env" + std::to_string(run)))
			.find("\n" + variable + "\n") != std::string::npos;
	}

	libsocial::ytdlp_options options(void) const
	{
		libsocial::ytdlp_options o;

		o.enabled = true;
		o.path = LIBSOCIAL_FAKE_YTDLP;
		o.environment["FAKE_DIR"] = dir_.string();
		return o;
	}

private:
	std::filesystem::path	dir_;
};

#endif /* #ifndef LIBSOCIAL__TESTS__FAKE_YTDLP__HPP */
