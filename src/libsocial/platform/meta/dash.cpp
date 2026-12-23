// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/platform/meta/dash.hpp>
#include <libsocial/util/html.hpp>
#include <libsocial/util/url.hpp>

#include <algorithm>
#include <cstdlib>

namespace libsocial {

namespace {

/* A "Representation" of the manifest: one file. */
struct version {
	std::string	mime_type;
	int		width = 0;
	int		height = 0;
	long		bandwidth = 0;
	std::string	url;

	int shorter(void) const { return std::min(width, height); }
};

} /* namespace */

static std::string attribute(const html_scanner &tag, const char *name)
{
	std::string v;

	tag.attribute(name, &v);
	return v;
}

static int get_size(const html_scanner &tag, const char *name)
{
	const long v = std::strtol(attribute(tag, name).c_str(), nullptr, 10);

	return v > 0 && v < 100000 ? static_cast<int>(v) : 0;
}

/* XML is read well enough by the HTML scanner, which lowers the names. */
void use_larger_video(std::string_view manifest, media_item *item)
{
	html_scanner tag(manifest);
	version best, sound, v;

	while (tag.next()) {
		url u;

		if (tag.name() == "representation") {
			v = version();
			v.mime_type = attribute(tag, "mimetype");
			v.width = get_size(tag, "width");
			v.height = get_size(tag, "height");
			v.bandwidth = std::strtol(
				attribute(tag, "bandwidth").c_str(), nullptr,
				10);
			continue;
		}
		if (tag.name() != "baseurl" ||
		    !url::parse(html_decode(tag.text()), &u))
			continue;
		v.url = u.str();
		if (v.mime_type == "audio/mp4" &&
		    (sound.url.empty() || v.bandwidth > sound.bandwidth))
			sound = v;
		if (v.mime_type == "video/mp4" &&
		    (v.shorter() > best.shorter() ||
		     (v.shorter() == best.shorter() &&
		      v.bandwidth > best.bandwidth)))
			best = v;
		v = version();
	}
	if (sound.url.empty() || best.shorter() <= kMetaCompleteSize)
		return;
	item->url = best.url;
	item->sound_url = sound.url;
	item->width = best.width;
	item->height = best.height;
}

} /* namespace libsocial */
