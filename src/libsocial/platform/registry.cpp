// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/platform/facebook/facebook.hpp>
#include <libsocial/platform/instagram/instagram.hpp>
#include <libsocial/platform/platform.hpp>
#include <libsocial/platform/threads/threads.hpp>
#include <libsocial/platform/x/x.hpp>
#ifdef LIBSOCIAL_YTDLP
#include <libsocial/platform/youtube/youtube.hpp>
#endif

namespace libsocial {

platform_module::~platform_module(void) = default;

/*
 * An array and not self-registration from static constructors, which a
 * linker drops from static libraries without a word.
 */
const platform_table &all_platforms(void)
{
	static const facebook_module facebook;
	static const instagram_module instagram;
	static const threads_module threads;
	static const x_module x;
#ifdef LIBSOCIAL_YTDLP
	static const youtube_module youtube;
#endif
	static const platform_table table = {
		&facebook, &instagram, &threads, &x,
#ifdef LIBSOCIAL_YTDLP
		&youtube,
#endif
	};

	return table;
}

const platform_module *find_platform(const platform_table &table,
				     const url &link)
{
	for (const platform_module *m : table) {
		if (m->takes(link))
			return m;
	}
	return nullptr;
}

const platform_module *find_platform(const platform_table &table,
				     platform_id id)
{
	for (const platform_module *m : table) {
		if (m->id() == id)
			return m;
	}
	return nullptr;
}

/* The Chrome that requests say they come from. */
static const int kChromeVersion = 143;

/*
 * Chrome names itself, Chromium, and a brand that does not exist, so that
 * servers do not rely on a fixed list. The name of the last one, its version
 * and the order depend on Chrome's version alone.
 */
std::string chrome_brands(int version)
{
	static const char kMarks[] = " (:-./);=?_";
	static const int kMarkCount = sizeof(kMarks) - 1;
	static const char *const kVersions[] = { "8", "99", "24" };
	static const int kOrders[][3] = {
		{ 0, 1, 2 }, { 0, 2, 1 }, { 1, 0, 2 },
		{ 1, 2, 0 }, { 2, 0, 1 }, { 2, 1, 0 },
	};
	const std::string own = "\";v=\"" + std::to_string(version) + "\"";
	const std::string brands[] = {
		std::string("\"Not") + kMarks[version % kMarkCount] + "A" +
			kMarks[(version + 1) % kMarkCount] + "Brand\";v=\"" +
			kVersions[version % 3] + "\"",
		"\"Chromium" + own,
		"\"Google Chrome" + own,
	};
	const int *order = kOrders[version % 6];
	std::string out[3];

	for (int i = 0; i < 3; i++)
		out[order[i]] = brands[i];
	return out[0] + ", " + out[1] + ", " + out[2];
}

/*
 * In Chrome's order, and with all that it sends but the types of pictures
 * in "Accept": a server could answer with another file than the photo that
 * was uploaded.
 *
 * They have to fit each other: Facebook refuses a browser's User-Agent
 * without the Sec-Fetch headers that such a browser would send.
 */
std::vector<http_header> browser_headers(void)
{
	return {
		{ "sec-ch-ua", chrome_brands(kChromeVersion) },
		{ "sec-ch-ua-mobile", "?0" },
		{ "sec-ch-ua-platform", "\"Linux\"" },
		{ "Upgrade-Insecure-Requests", "1" },
		{ "User-Agent", "Mozilla/5.0 (X11; Linux x86_64) "
		  "AppleWebKit/537.36 (KHTML, like Gecko) Chrome/" +
		  std::to_string(kChromeVersion) + ".0.0.0 Safari/537.36" },
		{ "Accept", "text/html,application/xhtml+xml,"
		  "application/xml;q=0.9,*/*;q=0.8" },
		{ "Sec-Fetch-Site", "none" },
		{ "Sec-Fetch-Mode", "navigate" },
		{ "Sec-Fetch-User", "?1" },
		{ "Sec-Fetch-Dest", "document" },
		{ "Accept-Language", "en-US,en;q=0.9" },
	};
}

std::vector<http_header> platform_module::headers(void) const
{
	return browser_headers();
}

error platform_module::download(const call_context &, const media_item &,
				const std::string &, std::string *) const
{
	return error(errc::internal, "no download without yt-dlp");
}

error login_wanted(const std::string &platform)
{
	return error(errc::login_required, platform + " asks for a login. The "
		     "post may not be public, or " + platform + " refuses this "
		     "address for a while because of too many requests");
}

void add_missing(post *p, const std::string &what)
{
	p->complete = false;
	if (!p->missing.empty())
		p->missing += "; ";
	p->missing += what;
}

const char *platform_name(platform_id p) noexcept
{
	const platform_module *m = find_platform(all_platforms(), p);

	return m ? m->name() : "unknown";
}

platform_id platform_of(const std::string &link, bool with_ytdlp)
{
	url u;

	if (!url::parse(link, &u) || !u.upgrade())
		return platform_id::unknown;

	const platform_module *m = find_platform(all_platforms(), u);

	return m && (with_ytdlp || !m->needs_ytdlp()) ? m->id() :
		platform_id::unknown;
}

platform_id platform_of(const std::string &link)
{
	return platform_of(link, false);
}

} /* namespace libsocial */
