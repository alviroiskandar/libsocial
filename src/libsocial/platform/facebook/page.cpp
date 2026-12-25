// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/platform/facebook/page.hpp>
#include <libsocial/platform/meta/dash.hpp>
#include <libsocial/platform/platform.hpp>
#include <libsocial/util/html.hpp>
#include <libsocial/util/json.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace libsocial {

static const char kSite[] = "https://www.facebook.com/";

/*
 * A photo's address ends in the size to scale it down to, "ctp", which
 * the signature does not cover: without it the photo comes whole. All
 * other parameters are signed.
 */
static bool full_size(const std::string &address, std::string *out)
{
	url u;

	if (!url::parse(address, &u))
		return false;
	u.remove_parameter("ctp");
	*out = u.str();
	return true;
}

bool read_facebook_embed(std::string_view page, facebook_embed *out)
{
	html_scanner tag(page);
	facebook_embed e;
	url base;

	url::parse(kSite, &base);
	while (tag.next()) {
		std::string v;
		url u;

		if (tag.name() == "abbr" && !e.created_at &&
		    tag.attribute("data-utime", &v))
			e.created_at = std::strtoll(v.c_str(), nullptr, 10);

		/* Links inside the text do not have the "ref". */
		facebook_link l;

		if (e.permalink.id.empty() && tag.name() == "a" &&
		    tag.attribute("href", &v) && base.resolve(v, &u) &&
		    u.parameter("ref", &v) && v == "embed_post" &&
		    parse_facebook_link(u, &l) && l.located())
			e.permalink = std::move(l);
	}
	if (e.permalink.id.empty())
		return false;
	*out = std::move(e);
	return true;
}

/*
 * The page's button for sharing has the address. Other links do not do:
 * those in the video's text have the same "ref" and may lead to other
 * videos.
 */
error read_facebook_video_embed(std::string_view page, std::string *id)
{
	html_scanner tag(page);
	url base;

	url::parse(kSite, &base);
	while (tag.next()) {
		facebook_link l;
		std::string v;
		url u, video;

		if (tag.name() == "a" && tag.attribute("href", &v) &&
		    base.resolve(v, &u) && u.path() == "/sharer/sharer.php" &&
		    u.parameter("ref", &v) && v == "embed_video" &&
		    u.parameter("u", &v) && url::parse(v, &video) &&
		    parse_facebook_link(video, &l) && l.video) {
			*id = l.id;
			return error();
		}
	}
	if (page.find("video_id") != std::string_view::npos)
		return error(errc::layout_changed, "Facebook's page of the "
			     "video is not as libsocial knows it");
	return error(errc::unavailable, "Facebook shows no video there: it is "
		     "deleted, private, or never was");
}

namespace {

/* The tags that describe the page to those who link to it. */
struct preview {
	std::string	url;
	std::string	title;
	std::string	description;
	std::string	image;
};

} /* namespace */

static preview read_preview(std::string_view page)
{
	html_scanner tag(page);
	preview p;

	while (tag.next()) {
		std::string property, content;

		if (tag.name() != "meta" ||
		    !tag.attribute("property", &property) ||
		    !tag.attribute("content", &content))
			continue;
		if (property == "og:url")
			p.url = content;
		else if (property == "og:title")
			p.title = content;
		else if (property == "og:description")
			p.description = content;
		else if (property == "og:image")
			p.image = content;
	}
	return p;
}

/*
 * The object with everything on the post. Objects with other post IDs are
 * other people's posts, and those with this ID but without these fields
 * are parts of the post, such as its comments.
 */
static bool find_story(std::string_view page, const std::string &id,
		       json_document *doc, json_object *out)
{
	const std::string mark = "\"post_id\":\"" + id + "\"";
	html_scanner tag(page);

	while (tag.next()) {
		std::string type;

		if (tag.name() != "script" || !tag.attribute("type", &type) ||
		    type != "application/json" ||
		    tag.raw_text().find(mark) == std::string_view::npos ||
		    !doc->parse(tag.raw_text()))
			continue;

		auto is_story = [&](const json_object &o) {
			json_object sections;
			json_array attachments;
			std::int64_t t;

			return json_string(o, "/post_id") == id &&
			       json_get(o, "/creation_time", &t) &&
			       json_get(o, "/attachments", &attachments) &&
			       json_get(o, "/comet_sections/content/story",
					&sections);
		};

		if (doc->find(is_story, out))
			return true;
	}
	return false;
}

/*
 * The address says how large the photo is at most, "cstp=mx2048x1365",
 * which without "ctp" is how large it comes.
 */
static void read_size(const std::string &address, media_item *out)
{
	std::string v;
	int width, height;
	char rest;
	url u;

	if (url::parse(address, &u) && u.parameter("cstp", &v) &&
	    std::sscanf(v.c_str(), "mx%5dx%5d%c", &width, &height, &rest) == 2) {
		out->width = width;
		out->height = height;
	}
}

/* False when it is no photo, or has no address. */
static bool read_photo(const json_object &m, const char *address,
		       media_item *out)
{
	std::int64_t width, height;

	if (json_string(m, "/__typename") != "Photo" ||
	    !full_size(json_string(m, address), &out->url))
		return false;
	out->id = json_string(m, "/id");
	out->description = json_string(m, "/accessibility_caption");
	if (json_get(m, "/viewer_image/width", &width) &&
	    json_get(m, "/viewer_image/height", &height)) {
		out->width = static_cast<int>(width);
		out->height = static_cast<int>(height);
	} else {
		read_size(out->url, out);
	}
	return true;
}

/*
 * The files of a video. Both of these have picture and sound. The size that
 * comes with them is that of the original, which can be larger than either,
 * so it is left out.
 */
static void read_files(const json_object &files, bool largest, media_item *out)
{
	out->url = json_string(files, "/browser_native_hd_url");
	if (out->url.empty())
		out->url = json_string(files, "/browser_native_sd_url");
	if (largest)
		use_larger_video(json_string(files,
					     "/dash_manifest_xml_string"),
				 out);
}

/* A video that a post lists. */
static bool read_video(const json_object &m, bool largest, media_item *out)
{
	static const char *const kPlaces[] = {
		"/videoDeliveryLegacyFields",
		"/video_grid_renderer/video/videoDeliveryLegacyFields",
	};

	if (json_string(m, "/__typename") != "Video")
		return false;
	out->type = media_type::video;
	out->id = json_string(m, "/id");
	for (const char *place : kPlaces) {
		json_object files;

		if (out->url.empty() && json_get(m, place, &files))
			read_files(files, largest, out);
	}
	/* Without a file, the video's own page has it. */
	return !out->url.empty() || !out->id.empty();
}

/*
 * The preview of a page elsewhere. Its address may be wrapped into one of
 * l.facebook.com, which counts who follows it.
 */
static bool read_link(const json_object &attachment, post *out)
{
	static const char kLink[] =
		"/story_attachment_link_renderer/attachment/web_link/url";
	post_link link;
	std::string to;
	url u;

	if (json_string(attachment, "/media/__typename") !=
		    "GenericAttachmentMedia" ||
	    !url::parse(json_string(attachment, kLink), &u))
		return false;
	if (u.host() == "l.facebook.com" && u.parameter("u", &to) &&
	    !url::parse(to, &u))
		return false;
	u.remove_parameter("fbclid");
	link.url = u.str();
	link.title = json_string(attachment, "/title_with_entities/text");
	out->links.push_back(std::move(link));
	return true;
}

static std::string unreadable(const std::string &kind)
{
	return "an attachment that libsocial cannot read" +
	       (kind.empty() ? "" : " (" + kind + ")");
}

static void read_album(const json_object &a, const json_array &items,
		       bool largest, facebook_album *album, post *out)
{
	album->set = json_string(a, "/mediaset_token");
	for (const auto &i : items) {
		media_item item;
		json_object o, m;

		if (i.get(o) != simdjson::SUCCESS ||
		    !json_get(o, "/media", &m)) {
			album->listed.push_back("");
			add_missing(out, unreadable(""));
			continue;
		}
		album->listed.push_back(json_string(m, "/id"));
		if (read_photo(m, "/viewer_image/uri", &item) ||
		    read_video(m, largest, &item))
			out->media.push_back(std::move(item));
		else
			add_missing(out, unreadable(
					json_string(m, "/__typename")));
	}
	if (!json_get(a, "/all_subattachments/count", &album->count))
		add_missing(out, "perhaps more photos, which Facebook did not "
			    "count");
}

static void read_attachment(const json_object &a, bool largest,
			    facebook_album *album, post *out)
{
	json_object m, inner;
	json_array items;
	media_item item;

	/* It is there, and empty, for a single photo. */
	if (json_get(a, "/styles/attachment", &inner) &&
	    json_get(inner, "/all_subattachments/nodes", &items) &&
	    items.size() > 0)
		return read_album(inner, items, largest, album, out);
	if (json_get(a, "/styles/attachment/media", &m) &&
	    (read_photo(m, "/photo_image/uri", &item) ||
	     read_video(m, largest, &item))) {
		out->media.push_back(std::move(item));
		return;
	}
	if (json_get(a, "/styles/attachment", &inner) && read_link(inner, out))
		return;

	std::string kind = json_string(a, "/media/__typename");

	if (kind.empty())
		kind = json_string(a, "/styles/__typename");
	add_missing(out, unreadable(kind));
}

/* Takes the owner from the address, where the author's data lack it. */
static void use_owner(const facebook_link &l, post_author *out)
{
	if (l.owner.empty())
		return;
	if (l.owner.find_first_not_of("0123456789") != std::string::npos)
		out->username = l.owner;
	else if (out->id.empty())
		out->id = l.owner;
	if (out->url.empty())
		out->url = kSite + l.owner;
}

/* A post that shares another one need not have anything of its own. */
static void read_content(const json_object &content,
			 const json_array &attachments, bool shares,
			 bool largest, facebook_album *album, post *out)
{
	out->text = json_string(content, "/message/text");
	out->author.id = json_string(content, "/actors/0/id");
	out->author.name = json_string(content, "/actors/0/name");
	out->author.url = json_string(content, "/actors/0/url");
	for (const auto &a : attachments) {
		json_object o;

		if (a.get(o) == simdjson::SUCCESS)
			read_attachment(o, largest, album, out);
		else
			add_missing(out, "an attachment");
	}
	if (!shares && out->text.empty() && out->media.empty() &&
	    out->links.empty() && out->complete)
		add_missing(out, "its content, which libsocial did not find");
}

/* The time is not in the object with the rest, but in the post's header. */
static void read_shared_time(const json_object &story, std::int64_t *out)
{
	static const char kHeader[] = "/attached_story/comet_sections"
		"/context_layout/story/comet_sections/metadata";
	json_array parts;

	if (!json_get(story, kHeader, &parts))
		return;
	for (const auto &p : parts) {
		json_object part;

		if (p.get(part) == simdjson::SUCCESS &&
		    json_get(part, "/story/creation_time", out))
			return;
	}
}

/* nullptr when the page does not say what the shared post is. */
static std::shared_ptr<post> read_shared(const json_object &story,
					 const json_object &shared,
					 bool largest, facebook_album *album)
{
	const auto out = std::make_shared<post>();
	json_array attachments;
	json_object another;
	facebook_link l;
	url u;

	out->id = json_string(shared, "/post_id");
	if (out->id.empty() ||
	    !url::parse(json_string(shared, "/wwwURL"), &u) ||
	    !parse_facebook_link(u, &l) || !l.share.empty() ||
	    !l.watch.empty() ||
	    !json_get(shared, "/attachments", &attachments))
		return nullptr;

	const bool shares = json_get(shared, "/attached_story", &another);

	read_content(shared, attachments, shares, largest, album, out.get());
	read_shared_time(story, &out->created_at);
	use_owner(l, &out->author);
	if (l.video) {
		/* As when the video itself is fetched. */
		out->id = l.id;
		out->url = kSite + ("reel/" + l.id);
	} else if (l.located()) {
		l.id = out->id;
		out->url = l.address();
	} else {
		out->url = u.str();
	}
	if (shares)
		add_missing(out.get(), "the post that it shares");
	return out;
}

static void read_story(const json_object &story, bool largest,
		       facebook_album *album, facebook_album *shared_album,
		       post *out)
{
	json_object content, shared;
	json_array attachments;

	json_get(story, "/comet_sections/content/story", &content);
	json_get(story, "/creation_time", &out->created_at);
	json_get(story, "/attachments", &attachments);

	const bool shares = json_get(content, "/attached_story", &shared);

	read_content(content, attachments, shares, largest, album, out);
	if (!shares)
		return;
	out->shared = read_shared(story, shared, largest, shared_album);
	if (!out->shared)
		add_missing(out, "the post that it shares");
}

/*
 * Photos are below a directory "...-6", the picture of the author, which
 * a post without a photo shows in its preview, below one with "-1".
 */
static bool is_foreign_picture(const url &u)
{
	/* "external-...", the picture of a page that the post links to. */
	if (u.host().compare(0, 8, "external") == 0)
		return true;

	const std::vector<std::string> path = u.segments();

	return path.size() > 1 && path[1].size() > 2 &&
	       path[1].compare(path[1].size() - 2, 2, "-1") == 0;
}

/*
 * In a group, the title is the text once more, and not the author. Of a
 * post that shares another one, the photo is the other's, and without a
 * text of its own so is the text. The preview does not tell such a post.
 */
static void use_preview(const preview &p, const facebook_link &l, post *out)
{
	media_item item;
	url image;

	if (l.group.empty())
		out->author.name = p.title;
	out->text = p.description;
	if (url::parse(p.image, &image) && !is_foreign_picture(image) &&
	    full_size(p.image, &item.url))
		out->media.push_back(std::move(item));
	add_missing(out, "Facebook sent only a preview, which shows one photo "
		    "at most, may shorten the text and has no time; if the "
		    "post shares another one, the photo and the text may be "
		    "the other's");
}

/* Facebook answers with status 200 for posts that are not there. */
static error no_post(void)
{
	return error(errc::unavailable, "Facebook shows no post there: it is "
		     "deleted, private, or never was");
}

error read_facebook_page(std::string_view page, bool largest_video, post *out,
			 facebook_album *album, facebook_album *shared_album)
{
	const preview p = read_preview(page);
	json_document doc;
	json_object story;
	facebook_link l;
	url u;

	if (p.url.empty())
		return no_post();
	if (!url::parse(p.url, &u) || !parse_facebook_link(u, &l) ||
	    !l.located() || l.video ||
	    l.id.compare(0, 5, "pfbid") == 0)
		return error(errc::layout_changed,
			     "Facebook's page is about something else than a "
			     "post: " + p.url);

	/* Whatever ID was asked for, this is the post's. */
	out->id = l.id;
	out->url = l.address();
	if (find_story(page, l.id, &doc, &story))
		read_story(story, largest_video, album, shared_album, out);
	else
		use_preview(p, l, out);
	use_owner(l, &out->author);
	return error();
}

/* The list of the album's page, known by the photos that are known. */
static bool find_album(std::string_view page, const facebook_album &album,
		       json_document *doc, json_object *out)
{
	const auto is_album = [&](const json_object &o) {
		std::vector<std::string> ids;
		json_array edges;

		if (!json_get(o, "/media/edges", &edges))
			return false;
		for (const auto &e : edges) {
			json_object edge;

			if (e.get(edge) == simdjson::SUCCESS)
				ids.push_back(json_string(edge, "/node/id"));
		}
		return std::all_of(album.listed.begin(), album.listed.end(),
				   [&](const std::string &id) {
			return std::find(ids.begin(), ids.end(), id) !=
			       ids.end();
		});
	};
	html_scanner tag(page);

	while (tag.next()) {
		std::string type;

		if (tag.name() == "script" && tag.attribute("type", &type) &&
		    type == "application/json" &&
		    tag.raw_text().find("\"edges\"") !=
			    std::string_view::npos &&
		    doc->parse(tag.raw_text()) && doc->find(is_album, out))
			return true;
	}
	return false;
}

void add_facebook_album(std::string_view page, const facebook_album &album,
			post *out)
{
	std::int64_t have = static_cast<std::int64_t>(album.listed.size());
	json_document doc;
	json_object found;
	json_array edges;

	if (find_album(page, album, &doc, &found) &&
	    json_get(found, "/media/edges", &edges)) {
		for (const auto &e : edges) {
			json_object edge, m;
			media_item item;

			if (e.get(edge) != simdjson::SUCCESS ||
			    !json_get(edge, "/node", &m) ||
			    std::find(album.listed.begin(), album.listed.end(),
				      json_string(m, "/id")) !=
				    album.listed.end())
				continue;
			have++;
			if (read_photo(m, "/image/uri", &item) ||
			    read_video(m, false, &item))
				out->media.push_back(std::move(item));
			else
				add_missing(out, unreadable(json_string(
							m, "/__typename")));
		}
	}
	if (have < album.count)
		add_missing(out, std::to_string(album.count - have) +
			    " of its " + std::to_string(album.count) +
			    " photos and videos");
}

bool is_facebook_video_page(std::string_view page, std::string *id)
{
	facebook_link l;
	url u;

	if (!url::parse(read_preview(page).url, &u) ||
	    !parse_facebook_link(u, &l) || !l.video)
		return false;
	*id = l.id;
	return true;
}

/*
 * The page goes on to other videos, whose files may come first. The one
 * asked for is known by its ID, at the video and at its player.
 */
static bool find_video(std::string_view page, const std::string &id,
		       json_document *doc, json_object *out)
{
	const auto is_video = [&](const json_object &o) {
		std::int64_t t;

		return json_string(o, "/id") == id &&
		       json_get(o, "/creation_story/creation_time", &t) &&
		       json_string(o, "/creation_story/short_form_video_context"
				   "/playback_video/id") == id;
	};
	html_scanner tag(page);

	while (tag.next()) {
		std::string type;

		if (tag.name() == "script" && tag.attribute("type", &type) &&
		    type == "application/json" &&
		    tag.raw_text().find(id) != std::string_view::npos &&
		    doc->parse(tag.raw_text()) && doc->find(is_video, out))
			return true;
	}
	return false;
}

error read_facebook_video(std::string_view page, const std::string &id,
			  bool largest_video, post *out)
{
	static const char kContext[] =
		"/creation_story/short_form_video_context";
	json_object video, context;
	json_document doc;
	media_item item;
	url u;

	if (read_preview(page).url.empty())
		return no_post();
	if (!find_video(page, id, &doc, &video) ||
	    !json_get(video, kContext, &context))
		return error(errc::layout_changed,
			     "Facebook's page of the video " + id +
			     " came without its data");

	out->id = id;
	out->url = kSite + ("reel/" + id);
	out->text = json_string(video, "/creation_story/message/text");
	json_get(video, "/creation_story/creation_time", &out->created_at);
	out->author.id = json_string(context, "/video_owner/id");
	out->author.name = json_string(context, "/video_owner/name");
	out->author.url = json_string(context, "/video_owner/url");
	if (url::parse(out->author.url, &u) && u.segments().size() == 1 &&
	    u.segments()[0] != "profile.php")
		out->author.username = u.segments()[0];

	if (json_get(context, "/playback_video/videoDeliveryLegacyFields",
		     &video))
		read_files(video, largest_video, &item);
	item.type = media_type::video;
	item.id = id;
	if (item.url.empty())
		add_missing(out, "the video, which has no address");
	else
		out->media.push_back(std::move(item));
	return error();
}

} /* namespace libsocial */
