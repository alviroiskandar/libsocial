// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * YouTube, by way of yt-dlp: docs/platforms/youtube.md has what this rests
 * on.
 */
#ifndef LIBSOCIAL__PLATFORM__YOUTUBE__YOUTUBE__HPP
#define LIBSOCIAL__PLATFORM__YOUTUBE__YOUTUBE__HPP

#include <libsocial/platform/platform.hpp>

namespace libsocial {

class youtube_module : public platform_module {
public:
	platform_id id(void) const override { return platform_id::youtube; }
	const char *name(void) const override { return "youtube"; }
	bool needs_ytdlp(void) const override { return true; }

	bool takes(const url &link) const override;
	error fetch(const call_context &ctx, const url &link,
		    post *out) const override;
	error check_media(const url &u) const override;
	error download(const call_context &ctx, const media_item &item,
		       const std::string &directory,
		       std::string *path) const override;
};

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__PLATFORM__YOUTUBE__YOUTUBE__HPP */
