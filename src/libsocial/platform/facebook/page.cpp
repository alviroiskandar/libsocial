// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/platform/facebook/page.hpp>
#include <libsocial/util/html.hpp>
#include <libsocial/util/json.hpp>

#include <cstdlib>

namespace libsocial {

static const char kSite[] = "https://www.facebook.com/";

static void add_missing(post *p, const std::string &what)
{
	p->complete = false;
	if (!p->missing.empty())
		p->missing += "; ";
	p->missing += what;
}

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
		    parse_facebook_link(u, &l) && !l.owner.empty())
			e.permalink = std::move(l);
	}
	if (e.permalink.id.empty())
		return false;
	*out = std::move(e);
	return true;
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

static void read_attachment(const json_object &a, post *out)
{
	json_object m, known;
	json_array more;
	media_item item;
	std::int64_t width, height;

	if (json_get(a, "/styles/attachment/all_subattachments/nodes", &more) &&
	    more.size() > 0)
		return add_missing(out, "some of its " +
				   std::to_string(more.size()) +
				   " or more photos");
	if (!json_get(a, "/styles/attachment/media", &m) ||
	    json_string(m, "/__typename") != "Photo" ||
	    !full_size(json_string(m, "/photo_image/uri"), &item.url)) {
		std::string kind = json_string(a, "/media/__typename");

		if (kind.empty())
			kind = json_string(a, "/styles/__typename");
		return add_missing(out, "an attachment that libsocial cannot "
				   "read" + (kind.empty() ? "" :
					     " (" + kind + ")"));
	}
	item.id = json_string(m, "/id");
	item.description = json_string(m, "/accessibility_caption");
	if (json_get(m, "/viewer_image/width", &width) &&
	    json_get(m, "/viewer_image/height", &height)) {
		item.width = static_cast<int>(width);
		item.height = static_cast<int>(height);
	}
	out->media.push_back(std::move(item));
}

static void read_story(const json_object &story, post *out)
{
	json_object content, shared;
	json_array attachments;

	json_get(story, "/comet_sections/content/story", &content);
	json_get(story, "/creation_time", &out->created_at);
	out->text = json_string(content, "/message/text");
	out->author.id = json_string(content, "/actors/0/id");
	out->author.name = json_string(content, "/actors/0/name");
	out->author.url = json_string(content, "/actors/0/url");

	json_get(story, "/attachments", &attachments);
	for (const auto &a : attachments) {
		json_object o;

		if (a.get(o) == simdjson::SUCCESS)
			read_attachment(o, out);
		else
			add_missing(out, "an attachment");
	}
	if (json_get(content, "/attached_story", &shared))
		add_missing(out, "the post that it shares");
	if (out->text.empty() && out->media.empty() && out->complete)
		add_missing(out, "its content, which libsocial did not find");
}

/*
 * Photos are below a directory "...-6", the picture of the author, which
 * a post without a photo shows in its preview, below one with "-1".
 */
static bool is_profile_picture(const url &u)
{
	const std::vector<std::string> path = u.segments();

	return path.size() > 1 && path[1].size() > 2 &&
	       path[1].compare(path[1].size() - 2, 2, "-1") == 0;
}

static void use_preview(const preview &p, post *out)
{
	media_item item;
	url image;

	out->author.name = p.title;
	out->text = p.description;
	if (url::parse(p.image, &image) && !is_profile_picture(image) &&
	    full_size(p.image, &item.url))
		out->media.push_back(std::move(item));
	add_missing(out, "Facebook sent only a preview, which shows one photo "
		    "at most, may shorten the text and has no time");
}

error read_facebook_page(std::string_view page, post *out)
{
	const preview p = read_preview(page);
	json_document doc;
	json_object story;
	facebook_link l;
	url u;

	/* Facebook answers with status 200 for posts that are not there. */
	if (p.url.empty())
		return error(errc::unavailable, "Facebook shows no post there: "
			     "it is deleted, private, or never was");
	if (!url::parse(p.url, &u) || !parse_facebook_link(u, &l) ||
	    l.owner.empty() || l.id.compare(0, 5, "pfbid") == 0)
		return error(errc::layout_changed,
			     "Facebook's page is about something else than a "
			     "post: " + p.url);

	/* Whatever ID was asked for, this is the post's. */
	out->id = l.id;
	out->url = kSite + l.owner + "/posts/" + l.id;
	if (find_story(page, l.id, &doc, &story))
		read_story(story, out);
	else
		use_preview(p, out);
	if (l.owner.find_first_not_of("0123456789") != std::string::npos)
		out->author.username = l.owner;
	else if (out->author.id.empty())
		out->author.id = l.owner;
	if (out->author.url.empty())
		out->author.url = kSite + l.owner;
	return error();
}

} /* namespace libsocial */
