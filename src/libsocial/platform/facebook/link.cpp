// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/platform/facebook/link.hpp>

#include <algorithm>

namespace libsocial {

static bool all_of(const std::string &s, bool (*good)(char))
{
	return !s.empty() && s.size() <= 128 &&
	       std::all_of(s.begin(), s.end(), good);
}

static bool is_digit(char c)
{
	return c >= '0' && c <= '9';
}

static bool is_alnum(char c)
{
	return is_digit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static bool is_id(const std::string &s)
{
	return all_of(s, is_digit) ||
	       (s.compare(0, 5, "pfbid") == 0 && all_of(s, is_alnum));
}

static bool is_owner(const std::string &s)
{
	return all_of(s, [](char c) { return is_alnum(c) || c == '.'; });
}

/* Not every host below facebook.com shows posts: l.facebook.com does not. */
static bool is_facebook(const std::string &host)
{
	static const char *const kHosts[] = {
		"facebook.com", "www.facebook.com", "m.facebook.com",
		"web.facebook.com", "mbasic.facebook.com", "fb.com",
		"www.fb.com", "m.fb.com",
	};

	return std::any_of(std::begin(kHosts), std::end(kHosts),
			   [&](const char *h) { return host == h; });
}

static bool from_query(const url &u, const char *name, facebook_link *out)
{
	return u.parameter(name, &out->id) && is_id(out->id);
}

/* "fb.watch/<code>/", the short links that videos used to have. */
static bool parse_watch_link(const std::vector<std::string> &path,
			     facebook_link *out)
{
	facebook_link l;

	if (path.size() != 1 || path[0] == "login" ||
	    !all_of(path[0], [](char c) {
		return is_alnum(c) || c == '-' || c == '_';
	    }))
		return false;
	l.watch = path[0];
	*out = std::move(l);
	return true;
}

bool parse_facebook_link(const url &u, facebook_link *out)
{
	const std::vector<std::string> path = u.segments();
	facebook_link l;

	if (u.host() == "fb.watch" || u.host() == "www.fb.watch")
		return parse_watch_link(path, out);
	if (!is_facebook(u.host()) || path.empty())
		return false;

	const std::string &first = path[0];

	if (path.size() == 1) {
		if (first == "photo" || first == "photo.php") {
			if (!from_query(u, "fbid", &l))
				return false;
		} else if (first == "permalink.php" || first == "story.php") {
			/* Here the owner is called "id". */
			if (!from_query(u, "story_fbid", &l) ||
			    !u.parameter("id", &l.owner) || !is_owner(l.owner))
				return false;
		} else if (first == "watch" || first == "video.php") {
			if (!from_query(u, "v", &l) || !all_of(l.id, is_digit))
				return false;
			l.video = true;
		} else if (all_of(first, is_digit)) {
			l.id = first;
		} else {
			return false;
		}
	} else if (path.size() == 2 && (first == "reel" || first == "reels")) {
		if (!all_of(path[1], is_digit))
			return false;
		l.id = path[1];
		l.video = true;
	} else if (first == "share") {
		/* "p", "r" and "v" tell posts, reels and videos apart. */
		if (path.size() > 3 || !all_of(path.back(), is_alnum) ||
		    (path.size() == 3 && path[1] != "p" && path[1] != "r" &&
		     path[1] != "v"))
			return false;
		l.share = "share/" + (path.size() == 3 ? path[1] + "/" : "") +
			path.back() + "/";
	} else if (first == "groups") {
		/* The group's page can be made to show a post at its top. */
		if (path.size() == 2) {
			if (!from_query(u, "multi_permalinks", &l))
				return false;
		} else if (path.size() == 4 &&
			   (path[2] == "posts" || path[2] == "permalink")) {
			l.id = path[3];
		} else {
			return false;
		}
		l.group = path[1];
		if (!is_owner(l.group) || !is_id(l.id))
			return false;
	} else if (path.size() >= 3 && path.size() <= 4 &&
		   path[1] == "videos") {
		if (!is_owner(first) || !all_of(path.back(), is_digit))
			return false;
		l.owner = first;
		l.id = path.back();
		l.video = true;
	} else if (path.size() >= 3 && path.size() <= 4 &&
		   (path[1] == "posts" || path[1] == "photos")) {
		/* A title of the post or an album may come before the ID. */
		if (!is_owner(first) || !is_id(path.back()))
			return false;
		l.owner = first;
		l.id = path.back();
	} else {
		return false;
	}
	*out = std::move(l);
	return true;
}

std::string facebook_username(const url &u)
{
	static const char *const kOthers[] = {
		"login", "checkpoint", "people", "groups", "watch",
	};
	const std::vector<std::string> path = u.segments();

	/* A profile without a name is at "people/<name>/<id>". */
	if (!is_facebook(u.host()) || path.size() != 1 || !u.query().empty())
		return "";

	const std::string &name = path[0];

	if (!is_owner(name) || all_of(name, is_digit) ||
	    (name.size() > 4 &&
	     name.compare(name.size() - 4, 4, ".php") == 0) ||
	    std::any_of(std::begin(kOthers), std::end(kOthers),
			[&](const char *o) { return name == o; }))
		return "";
	return name;
}

std::string facebook_link::address(void) const
{
	return "https://www.facebook.com/" +
	       (group.empty() ? owner : "groups/" + group) + "/posts/" + id;
}

} /* namespace libsocial */
