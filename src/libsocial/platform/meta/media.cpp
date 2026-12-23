// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/platform/meta/dash.hpp>
#include <libsocial/platform/meta/media.hpp>
#include <libsocial/platform/platform.hpp>

#include <algorithm>

namespace libsocial {

static int get_size(const json_object &o, const char *pointer)
{
	std::int64_t n = 0;

	return json_get(o, pointer, &n) && n > 0 && n < 100000 ?
		static_cast<int>(n) : 0;
}

/*
 * The first of the candidates is the photo in full size. A video has them
 * too, for its cover, which is not one more photo of the post.
 */
static void add_one(const json_object &o, std::int64_t type, bool largest,
		    post *out)
{
	media_item item;

	item.id = json_string(o, "/pk");
	item.description = json_string(o, "/accessibility_caption");
	if (type == kMetaPhoto) {
		item.url = json_string(o, "/image_versions2/candidates/0/url");
		item.width = get_size(o, "/original_width");
		item.height = get_size(o, "/original_height");
	} else {
		/*
		 * The original's size is not the file's, which is smaller
		 * more often than not.
		 */
		item.type = media_type::video;
		item.url = json_string(o, "/video_versions/0/url");
		item.width = get_size(o, "/video_versions/0/width");
		item.height = get_size(o, "/video_versions/0/height");
		if (largest)
			use_larger_video(json_string(o, "/video_dash_manifest"),
					 &item);
	}
	if (item.url.empty())
		return add_missing(out, type == kMetaPhoto ?
				   "a photo without an address" :
				   "a video without an address");
	out->media.push_back(std::move(item));
}

void add_meta_media(const json_object &o, bool largest_video, post *out)
{
	std::int64_t type = 0;
	json_array items;

	json_get(o, "/media_type", &type);
	if (type == kMetaPhoto || type == kMetaVideo)
		return add_one(o, type, largest_video, out);
	if (type != kMetaSeveral || !json_get(o, "/carousel_media", &items) ||
	    items.size() == 0)
		return add_missing(out, "media of an unknown kind (" +
				   std::to_string(type) + ")");

	for (const auto &i : items) {
		json_object item;

		type = 0;
		if (i.get(item) == simdjson::SUCCESS)
			json_get(item, "/media_type", &type);
		if (type == kMetaPhoto || type == kMetaVideo)
			add_one(item, type, largest_video, out);
		else
			add_missing(out, "an item of an unknown kind (" +
				    std::to_string(type) + ")");
	}
}

bool is_meta_shortcode(const std::string &s)
{
	return !s.empty() && s.size() <= 64 &&
	       std::all_of(s.begin(), s.end(), [](char c) {
		return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
		       (c >= 'A' && c <= 'Z') || c == '-' || c == '_';
	});
}

bool is_meta_media_host(const url &u)
{
	return u.host_within("cdninstagram.com") || u.host_within("fbcdn.net");
}

} /* namespace libsocial */
