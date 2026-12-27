// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Running yt-dlp (docs/design.md section 10, yt-dlp).
 */
#ifndef LIBSOCIAL__YTDLP__YTDLP__HPP
#define LIBSOCIAL__YTDLP__YTDLP__HPP

#include <libsocial/ytdlp.hpp>

namespace libsocial {

struct ytdlp_call {
	const ytdlp_options		&options;

	/* Before ytdlp_options::arguments, which can replace them. */
	std::vector<std::string>	defaults;

	/* After them, and so not to be replaced. */
	std::vector<std::string>	arguments;

	std::size_t			max_output = 64u << 20;

	/* Zero for no limit. */
	std::chrono::milliseconds	timeout{0};

	/* process_request::watch */
	std::function<error(void)>	watch = nullptr;
};

error call_ytdlp(const ytdlp_call &call, ytdlp_result *out);

/* What the error is that yt-dlp has written about. */
error ytdlp_failure(const std::string &errors);

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__YTDLP__YTDLP__HPP */
