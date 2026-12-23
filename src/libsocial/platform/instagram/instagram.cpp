// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/platform/instagram/instagram.hpp>
#include <libsocial/platform/meta/media.hpp>
#include <libsocial/util/html.hpp>
#include <libsocial/util/json.hpp>

namespace libsocial {

static const char kSite[] = "https://www.instagram.com/";

static bool parse_link(const url &u, std::string *code)
{
	const std::vector<std::string> path = u.segments();

	if (u.host() != "instagram.com" && u.host() != "www.instagram.com" &&
	    u.host() != "m.instagram.com" && u.host() != "instagr.am")
		return false;
	/* The user's name may come first: /<user>/p/<code>/. */
	if (path.size() != 2 && path.size() != 3)
		return false;

	const std::string &kind = path[path.size() - 2];

	if (kind != "p" && kind != "reel" && kind != "reels" && kind != "tv")
		return false;
	*code = path.back();
	return is_meta_shortcode(*code);
}

bool instagram_module::takes(const url &link) const
{
	std::string code;

	return parse_link(link, &code);
}

error instagram_module::check_media(const url &u) const
{
	if (is_meta_media_host(u))
		return error();
	return error(errc::refused_host, u.host() + " is not Instagram's");
}

static error check_page(const url &u)
{
	const std::vector<std::string> path = u.segments();

	if (!u.host_within("instagram.com"))
		return error(errc::refused_host,
			     u.host() + " is not Instagram's");
	if (path.size() >= 2 && path[0] == "accounts" && path[1] == "login")
		return error(errc::login_required,
			     "Instagram shows this only after a login");
	return error();
}

static void read_post(const json_object &o, const std::string &code,
		      bool largest_video, post *out)
{
	out->id = code;
	out->url = kSite + ("p/" + code + "/");
	out->author.id = json_string(o, "/user/pk");
	out->author.username = json_string(o, "/user/username");
	out->author.name = json_string(o, "/user/full_name");
	if (!out->author.username.empty())
		out->author.url = kSite + out->author.username + "/";
	out->text = json_string(o, "/caption/text");
	json_get(o, "/taken_at", &out->created_at);
	add_meta_media(o, largest_video, out);
}

/*
 * The post is the object below "xig_polaris_media". The user's latest
 * posts are in it, and may have the same post once more, without media.
 */
static error read_page(std::string_view page, const std::string &code,
		       bool largest_video, post *out)
{
	static const char kPost[] =
		"/xig_polaris_media/if_not_gated_logged_out";
	html_scanner tag(page);
	json_document doc;
	bool gone = false;

	while (tag.next()) {
		std::string type;
		json_object found, o;

		if (tag.name() != "script" || !tag.attribute("type", &type) ||
		    type != "application/json" || !doc.parse(tag.raw_text()))
			continue;
		if (doc.find([&](const json_object &c) {
			return json_string(c, "/xig_polaris_media/code") ==
			       code;
		}, &found)) {
			if (!json_get(found, kPost, &o))
				return error(errc::login_required,
					     "Instagram does not show this "
					     "post to everyone");
			read_post(o, code, largest_video, out);
			return error();
		}
		gone = gone || doc.find([](const json_object &c) {
			return json_string(c, "/initialRouteInfo/route/"
					   "tracePolicy") ==
			       "polaris.httpErrorPage";
		}, &found);
	}
	if (gone)
		return error(errc::unavailable, "Instagram shows no post there:"
			     " it is deleted, private, or never was");
	return error(errc::layout_changed,
		     "Instagram's page came without the post's data, as it "
		     "does for requests that are not like a browser's");
}

error instagram_module::fetch(const fetch_context &ctx, const url &link,
			      post *out) const
{
	std::string code;
	page p;
	url u;

	parse_link(link, &code);
	/* The other forms show the same, but "/reels/" is a feed of many. */
	url::parse(kSite + ("p/" + code + "/"), &u);
	if (error e = ctx.http.get_page(u, ctx.headers, check_page, &p))
		return e;
	return read_page(p.body, code, ctx.largest_video, out);
}

} /* namespace libsocial */
