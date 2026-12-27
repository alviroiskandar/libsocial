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
 * pages 12 did, so that six in a row do once in about 160 posts.
 */
static const int kAttempts = 6;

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
		return login_wanted("Facebook");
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
static error resolve(const call_context &ctx, const std::string &id,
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
			     "unless it is the ID of a public photo or video; a link "
			     "to the post that names its author works");
	return error();
}

/*
 * Finds what a shared link leads to. The redirect says it, so it is not
 * followed: where it goes may want a login, unlike the address that the
 * module makes of it, and it carries a mark of who shared the link.
 */
static error resolve_share(const call_context &ctx, const std::string &path,
			   facebook_link *out)
{
	const auto check = [&](const url &u) {
		facebook_link l;

		if (parse_facebook_link(u, &l)) {
			if (!l.share.empty())
				return error();
			*out = std::move(l);
			return error(errc::internal, "this is far enough");
		}
		if (error e = check_page(u))
			return e;
		return error(errc::unsupported_url,
			     "the shared link does not lead to a post: " +
			     u.str());
	};
	page p;
	const error e = ctx.http.get_page(make_url(path), ctx.headers, check,
					  &p);

	if (!out->id.empty() || !out->watch.empty())
		return error();
	if (e)
		return e;
	return error(errc::login_required,
		     "Facebook does not say without a login where the shared "
		     "link leads; it may be wrong, or the post not public");
}

/*
 * Finds the video of a link to fb.watch. That host itself wants a login,
 * also for good links, but the page that shows a video in other web sites
 * knows them.
 */
static error resolve_watch(const call_context &ctx, const std::string &code,
			   std::string *id)
{
	const std::string link = "https://fb.watch/" + code + "/";
	page p;

	if (error e = ctx.http.get_page(
			make_url("plugins/video.php?href=" + url_encode(link) +
				 "&show_text=true"),
			ctx.headers, check_page, &p))
		return e;
	return read_facebook_video_embed(p.body, id);
}

static error fetch_video(const call_context &ctx, const std::string &id,
			 post *out)
{
	page p;

	if (error e = ctx.http.get_page(make_url("reel/" + id), ctx.headers,
					check_page, &p))
		return e;
	return read_facebook_video(p.body, id, ctx.options.largest_video,
				   out);
}

/*
 * Fetches what the post's page left out of an album. The post is worth
 * having without it, so a failure makes it incomplete and is none.
 */
static void complete_album(const call_context &ctx,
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

/* Some lists name a video and not its file, which its own page has. */
static void complete_videos(const call_context &ctx, post *out)
{
	std::vector<media_item> media;

	for (media_item &item : out->media) {
		if (item.url.empty()) {
			post video;

			if (fetch_video(ctx, item.id, &video) ||
			    video.media.empty()) {
				add_missing(out, "the video " + item.id);
				continue;
			}
			item = video.media[0];
		}
		media.push_back(std::move(item));
	}
	out->media = std::move(media);
}

/* Fetches what the post's page names only, with requests of their own. */
static void complete(const call_context &ctx, const facebook_album &album,
		     post *out)
{
	if (album.cut())
		complete_album(ctx, album, out);
	complete_videos(ctx, out);
}

/*
 * Asks for the author's profile by its ID. Facebook redirects to the
 * address with the user name, which is not followed. The post is whole
 * without the name, so a failure changes nothing.
 */
static void find_username(const call_context &ctx, post_author *author)
{
	if (!author->username.empty() || author->id.empty())
		return;

	const url profile = make_url("profile.php?id=" +
				     url_encode(author->id));
	std::string name;
	page p;

	ctx.http.get_page(profile, ctx.headers, [&](const url &u) {
		if (error e = check_page(u))
			return e;
		name = facebook_username(u);
		if (name.empty())
			return error();
		return error(errc::internal, "this is far enough");
	}, &p);
	if (name.empty())
		return;
	author->username = name;
	if (author->url.empty())
		author->url = make_url(name).str();
}

static error fetch_link(const call_context &ctx, const url &link, post *out)
{
	facebook_embed embed;

	parse_facebook_link(link, &embed.permalink);
	if (!embed.permalink.share.empty()) {
		const std::string path = embed.permalink.share;

		embed.permalink = facebook_link();
		if (error e = resolve_share(ctx, path, &embed.permalink))
			return e;
	}
	if (!embed.permalink.watch.empty()) {
		std::string id;

		if (error e = resolve_watch(ctx, embed.permalink.watch, &id))
			return e;
		return fetch_video(ctx, id, out);
	}
	if (embed.permalink.video)
		return fetch_video(ctx, embed.permalink.id, out);
	if (!embed.permalink.located()) {
		const std::string id = embed.permalink.id;

		if (error e = resolve(ctx, id, &embed)) {
			/* An ID that is no photo's may be a video's. */
			if (e.code() != errc::login_required)
				return e;

			error v = fetch_video(ctx, id, out);

			return v.code() == errc::unavailable ? e : v;
		}
	}

	url address;

	url::parse(embed.permalink.address(), &address);

	for (int attempt = 1;; attempt++) {
		facebook_album album, shared_album;
		std::string video;
		post found;
		page p;

		if (error e = ctx.http.get_page(address, ctx.headers,
						check_page, &p))
			return e;
		if (is_facebook_video_page(p.body, &video))
			return fetch_video(ctx, video, out);
		if (error e = read_facebook_page(p.body,
						 ctx.options.largest_video,
						 &found, &album,
						 &shared_album))
			return e;
		if (found.created_at != 0 || attempt == kAttempts) {
			if (found.created_at == 0)
				found.created_at = embed.created_at;
			complete(ctx, album, &found);
			if (found.shared) {
				complete(ctx, shared_album,
					 found.shared.get());
				if (!found.shared->complete)
					add_missing(&found, "of the post that "
						    "it shares: " +
						    found.shared->missing);
			}
			*out = std::move(found);
			return error();
		}
		std::this_thread::sleep_for(ctx.options.retry_delay);
	}
}

error facebook_module::fetch(const call_context &ctx, const url &link,
			     post *out) const
{
	if (error e = fetch_link(ctx, link, out))
		return e;
	if (ctx.options.find_username) {
		find_username(ctx, &out->author);
		if (out->shared)
			find_username(ctx, &out->shared->author);
	}
	return error();
}

} /* namespace libsocial */
