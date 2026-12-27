// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/platform/meta/media.hpp>
#include <libsocial/platform/threads/threads.hpp>
#include <libsocial/util/html.hpp>
#include <libsocial/util/json.hpp>

#include <algorithm>

namespace libsocial {

/* The "media_type" of a post without media of its own. */
static const std::int64_t kText = 19;

namespace {

struct threads_link {
	std::string	user;	/* without the "@"; may be empty */
	std::string	code;

	/* The code is that of a shared link, which says nothing itself. */
	bool		share = false;
};

} /* namespace */

static bool is_threads(const url &u)
{
	return u.host_within("threads.com") || u.host_within("threads.net");
}

static bool is_user(const std::string &s)
{
	return !s.empty() && s.size() <= 64 &&
	       std::all_of(s.begin(), s.end(), [](char c) {
		return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
		       (c >= 'A' && c <= 'Z') || c == '.' || c == '_';
	});
}

static bool parse_link(const url &u, threads_link *out)
{
	const std::vector<std::string> path = u.segments();
	threads_link l;

	if (u.host() != "threads.com" && u.host() != "www.threads.com" &&
	    u.host() != "threads.net" && u.host() != "www.threads.net")
		return false;
	if (path.size() == 3 && path[0][0] == '@' && path[1] == "post") {
		l.user = path[0].substr(1);
		if (!is_user(l.user))
			return false;
	} else if (path.size() == 2 && path[0] == "share") {
		l.share = true;
	} else if (path.size() != 2 || (path[0] != "t" && path[0] != "post")) {
		return false;
	}
	l.code = path.back();
	if (!is_meta_shortcode(l.code))
		return false;
	*out = std::move(l);
	return true;
}

bool threads_module::takes(const url &link) const
{
	threads_link l;

	return parse_link(link, &l);
}

error threads_module::check_media(const url &u) const
{
	if (is_meta_media_host(u))
		return error();
	return error(errc::refused_host, u.host() + " is not Threads'");
}

static error no_post(void)
{
	return error(errc::unavailable, "Threads shows no post there: it is "
		     "deleted, private, or never was");
}

/*
 * A post that is not there redirects to the front page, which is full of
 * other people's posts.
 */
static error check_page(const url &u)
{
	const std::vector<std::string> path = u.segments();
	threads_link l;

	if (!is_threads(u))
		return error(errc::refused_host,
			     u.host() + " is not Threads'");
	if (parse_link(u, &l) && !l.share)
		return error();
	if (!path.empty() && path[0] == "login")
		return login_wanted("Threads");
	return no_post();
}

/*
 * Finds the post that a shared link leads to. The redirect says it, and is
 * not followed: it carries a mark of who shared the link.
 */
static error resolve_share(const call_context &ctx, const std::string &code,
			   threads_link *out)
{
	bool found = false;
	page p;
	url u;

	url::parse("https://www.threads.com/share/" + code, &u);

	const error e = ctx.http.get_page(u, ctx.headers, [&](const url &to) {
		const std::vector<std::string> path = to.segments();
		threads_link l;

		if (parse_link(to, &l)) {
			if (l.share)
				return error();
			*out = std::move(l);
			found = true;
			return error(errc::internal, "this is far enough");
		}
		/* The front page is where posts that are gone lead. */
		if (is_threads(to) && !path.empty() && path[0] != "login")
			return error(errc::unsupported_url, "the shared link "
				     "does not lead to a post: https://" +
				     to.host() + to.path());
		return check_page(to);
	}, &p);

	if (found)
		return error();
	if (e)
		return e;
	return error(errc::unavailable, "Threads does not say where the shared "
		     "link leads: it may be wrong, or its post deleted or "
		     "private");
}

static bool is_set(const json_object &o, const char *pointer)
{
	simdjson::dom::element e;

	return o.at_pointer(pointer).get(e) == simdjson::SUCCESS &&
	       !e.is_null();
}

/* What a post can hold beside its text and its own media. */
static void read_attachments(const json_object &o, bool largest_video,
			     post *out)
{
	static const char kInfo[] = "/text_post_app_info";
	static const char kForeign[] =
		"/text_post_app_info/share_info/quoted_attachment_post";
	static const char kGone[] = "/text_post_app_info/share_info/"
		"quoted_attachment_post_unavailable";
	json_object info, foreign;
	bool gone = false;

	/*
	 * Somebody else's photo or video, put into this post without being
	 * quoted. The media are this post's as a reader sees it; the text
	 * that came with them is not.
	 */
	if (json_get(o, kForeign, &foreign))
		add_meta_media(foreign, largest_video, out);
	if (o.at_pointer(kGone).get(gone) == simdjson::SUCCESS && gone)
		add_missing(out, "an attached post that is not available");
	if (is_set(o, "/text_post_app_info/share_info/quoted_post"))
		add_missing(out, "the post that it quotes");
	if (is_set(o, "/text_post_app_info/share_info/reposted_post"))
		add_missing(out, "the post that it shares");
	if (is_set(o, "/giphy_media_info"))
		add_missing(out, "an animated picture");
	if (is_set(o, "/audio"))
		add_missing(out, "a voice note");

	if (!json_get(o, kInfo, &info))
		return;

	post_link link;

	/* "raw_url" leads there directly, "url" by way of Threads. */
	link.url = json_string(info, "/link_preview_attachment/raw_url");
	link.title = json_string(info, "/link_preview_attachment/title");
	if (!link.url.empty())
		out->links.push_back(std::move(link));
	for (const auto &field : info) {
		static const std::string_view kEnd = "_attachment_info";
		const std::string_view key = field.key;

		if (key.size() > kEnd.size() &&
		    key.substr(key.size() - kEnd.size()) == kEnd &&
		    !field.value.is_null())
			add_missing(out, "an attachment of an unknown kind (" +
				    std::string(key) + ")");
	}
}

static void read_post(const json_object &o, const std::string &code,
		      bool largest_video, post *out)
{
	std::int64_t type = 0;

	out->id = code;
	out->author.id = json_string(o, "/user/pk");
	out->author.username = json_string(o, "/user/username");
	out->author.name = json_string(o, "/user/full_name");
	out->author.url = "https://www.threads.com/@" + out->author.username;
	out->url = out->author.url + "/post/" + code;
	out->text = json_string(o, "/caption/text");
	json_get(o, "/taken_at", &out->created_at);
	json_get(o, "/media_type", &type);
	if (type != kText)
		add_meta_media(o, largest_video, out);
	read_attachments(o, largest_video, out);
	if (json_string(o, "/product_type") == "carousel_item")
		add_missing(out, "the post that this is an item of");
}

/*
 * The post is what "data" holds as "media". Its code is not enough to
 * know it by: a reply that quotes the post has a copy of it. Replies and
 * suggested posts are whole posts as well, of other codes.
 */
static error read_page(std::string_view page, const std::string &code,
		       bool largest_video, post *out)
{
	html_scanner tag(page);
	json_document doc;

	while (tag.next()) {
		std::string type;
		json_object found, o;

		if (tag.name() != "script" || !tag.attribute("type", &type) ||
		    type != "application/json" || !doc.parse(tag.raw_text()) ||
		    !doc.find([&](const json_object &c) {
			std::int64_t t;

			return json_string(c, "/data/media/code") == code &&
			       json_get(c, "/data/media/taken_at", &t);
		    }, &found) || !json_get(found, "/data/media", &o))
			continue;
		read_post(o, code, largest_video, out);
		return error();
	}
	return error(errc::layout_changed,
		     "Threads' page came without the post's data, as it does "
		     "for requests that are not like a browser's");
}

error threads_module::fetch(const call_context &ctx, const url &link,
			    post *out) const
{
	threads_link l;
	page p;
	url u;

	parse_link(link, &l);
	if (l.share) {
		const std::string code = l.code;

		if (error e = resolve_share(ctx, code, &l))
			return e;
	}
	/* Without the user it takes one redirect more. */
	url::parse("https://www.threads.com/" +
		   (l.user.empty() ? "t/" : "@" + l.user + "/post/") + l.code,
		   &u);
	if (error e = ctx.http.get_page(u, ctx.headers, check_page, &p))
		return e;

	const error e = read_page(p.body, l.code, ctx.options.largest_video,
				  out);

	/* The address by the code alone leads on if there is such a post. */
	if (e && parse_link(p.address, &l) && l.user.empty())
		return no_post();
	return e;
}

} /* namespace libsocial */
