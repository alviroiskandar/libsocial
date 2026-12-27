// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * In the place of ytdlp.cpp when the library is built without yt-dlp: the
 * functions are there, so that programs need not be built for either, and
 * nothing in the library can start a program.
 */
#include <libsocial/ytdlp.hpp>

namespace libsocial {

bool has_ytdlp(void) noexcept
{
	return false;
}

static error not_built(void)
{
	return error(errc::program_missing,
		     "libsocial was built without support for yt-dlp");
}

error run_ytdlp(const ytdlp_options &, const std::vector<std::string> &,
		ytdlp_result *out)
{
	if (out)
		*out = ytdlp_result();
	return not_built();
}

error ytdlp_version(const ytdlp_options &, std::string *)
{
	return not_built();
}

} /* namespace libsocial */
