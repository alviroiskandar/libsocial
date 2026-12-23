// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/platform/facebook/facebook.hpp>
#include <libsocial/platform/facebook/link.hpp>
#include <libsocial/platform/facebook/page.hpp>

#include <thread>

namespace libsocial {

/*
 * How often a page is asked for that comes without the post's data. Of 28
 * pages 12 did, so that four in a row do once in about 30 posts.
 */
static const int kAttempts = 4;

bool facebook_module::takes(const url &link) const
{
	facebook_link l;

	return parse_facebook_link(link, &l);
}

static error check_page(const url &u)
{
	const std::vector<std::string> path = u.segments();

	if (!u.host_within("facebook.com"))
		return error(errc::refused_host,
			     u.host() + " is not Facebook's");
	if (!path.empty() && (path[0] == "login" || path[0] == "login.php" ||
			      path[0] == "checkpoint"))
		return error(errc::login_required,
			     "Facebook shows this only after a login");
	return error();
}

error facebook_module::check_media(const url &u) const
{
	if (u.host_within("fbcdn.net"))
		return error();
	return error(errc::refused_host, u.host() + " is not Facebook's");
}

static url make_url(const std::string &path_and_query)
{
	url u;

	url::parse("https://www.facebook.com/" + path_and_query, &u);
	return u;
}

/*
 * Finds the permalink of an ID without an owner. Facebook wants a login
 * for all links that lack one, but not for the page that shows a post in
 * other web sites. That page knows IDs of photos only.
 */
static error resolve(const fetch_context &ctx, const std::string &id,
		     facebook_embed *out)
{
	const std::string photo =
		"https://www.facebook.com/photo.php?fbid=" + id;
	page p;

	if (error e = ctx.http.get_page(
			make_url("plugins/post.php?href=" + url_encode(photo) +
				 "&show_text=true"),
			ctx.headers, check_page, &p))
		return e;
	if (!read_facebook_embed(p.body, out))
		return error(errc::login_required,
			     "Facebook shows " + id + " only after a login, "
			     "unless it is the ID of a public photo; a link "
			     "to the post that names its author works");
	return error();
}

/*
 * Fetches what the post's page left out of an album. The post is worth
 * having without it, so a failure makes it incomplete and is none.
 */
static void complete_album(const fetch_context &ctx,
			   const facebook_album &album, post *out)
{
	page p;

	if (album.set.empty() ||
	    ctx.http.get_page(make_url("media/set/?set=" +
				       url_encode(album.set)),
			      ctx.headers, check_page, &p))
		p.body.clear();
	add_facebook_album(p.body, album, out);
}

error facebook_module::fetch(const fetch_context &ctx, const url &link,
			     post *out) const
{
	facebook_embed embed;

	parse_facebook_link(link, &embed.permalink);
	if (embed.permalink.owner.empty()) {
		if (error e = resolve(ctx, embed.permalink.id, &embed))
			return e;
	}

	const url address = make_url(embed.permalink.owner + "/posts/" +
				     embed.permalink.id);

	for (int attempt = 1;; attempt++) {
		facebook_album album;
		post found;
		page p;

		if (error e = ctx.http.get_page(address, ctx.headers,
						check_page, &p))
			return e;
		if (error e = read_facebook_page(p.body, &found, &album))
			return e;
		if (found.created_at != 0 || attempt == kAttempts) {
			if (found.created_at == 0)
				found.created_at = embed.created_at;
			if (album.cut())
				complete_album(ctx, album, &found);
			*out = std::move(found);
			return error();
		}
		std::this_thread::sleep_for(ctx.retry_delay);
	}
}

} /* namespace libsocial */
