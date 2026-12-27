// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/platform/x/x.hpp>
#include <libsocial/util/html.hpp>
#include <libsocial/util/json.hpp>

#include <algorithm>
#include <cstdio>

namespace libsocial {

/*
 * What X's own web page uses for visitors without a login. All three
 * belong to one version of that page and change with it: then posts fail
 * with layout_changed, and these have to be looked up again
 * (docs/platforms/x.md, Pages).
 */
static const char kKey[] =
	"AAAAAAAAAAAAAAAAAAAAANRILgAAAAAAnNwIzUejRCOuH5E6I8xn"
	"Zz4puTs%3D1Zv7ttfk8LF81IUq16cHjhLTvJu4FA33AGWWjCpTnA";
static const char kQuery[] = "srWRQ24SKx_MciiMs1CUbA/TweetResultByRestId";
static const char *const kSwitches[] = {
	"xclientsfeaturesappviewerisloggedin",
	"replydownvoteenabled",
	"xclientsfeaturestweetcomponentspostctapostctafetchenabled",
	"xclientsfeaturestweetcomponentsgrokanalyzepost",
	"xclientsfeaturestranslationgroktranslatedpostenabled",
	"xclientsfeaturestranslationnoteautotranslationenabled",
	"brandpartnerlabelenabled",
	"brandpartnerreviewenabled",
	"xclientsfeaturestweetcomponentsmediavideochaptersf"
	"etchenabled",
	"brandpartnertaggingenabled",
	"composerv2enabled",
	"xclientsfeaturestweetliveeventpostcontextliveevent"
	"postcontextenabled",
	"xclientsfeaturestweetsportspostcontextenabled",
};

static const char kGuest[] = "https://api.x.com/1.1/guest/activate.json";

static bool is_id(const std::string &s)
{
	return !s.empty() && s.size() <= 20 &&
	       std::all_of(s.begin(), s.end(),
			   [](char c) { return c >= '0' && c <= '9'; });
}

/*
 * The ID follows "status", whatever comes before it: a user, right or
 * wrong, "i", or "i/web". After it may come "photo/1".
 */
static bool parse_link(const url &u, std::string *id)
{
	static const char *const kHosts[] = {
		"x.com", "www.x.com", "mobile.x.com", "twitter.com",
		"www.twitter.com", "mobile.twitter.com", "m.twitter.com",
	};
	const std::vector<std::string> path = u.segments();

	if (std::none_of(std::begin(kHosts), std::end(kHosts),
			 [&](const char *h) { return u.host() == h; }))
		return false;
	for (std::size_t i = 1; i <= 2 && i + 1 < path.size(); i++) {
		if (path[i] != "status" && path[i] != "statuses")
			continue;
		if (i == 2 && (path[0] != "i" || path[1] != "web"))
			return false;
		*id = path[i + 1];
		return is_id(*id);
	}
	return false;
}

bool x_module::takes(const url &link) const
{
	std::string id;

	return parse_link(link, &id);
}

error x_module::check_media(const url &u) const
{
	if (u.host_within("twimg.com"))
		return error();
	return error(errc::refused_host, u.host() + " is not X's");
}

static error check_api(const url &u)
{
	if (u.host() == "api.x.com")
		return error();
	return error(errc::refused_host, u.host() + " is not X's");
}

/*
 * The bytes of the characters from "begin" to "end": X counts code
 * points, not bytes.
 */
static std::string slice(const std::string &s, std::int64_t begin,
			 std::int64_t end)
{
	std::int64_t at = -1;
	std::string out;

	for (char c : s) {
		if ((static_cast<unsigned char>(c) & 0xc0) != 0x80)
			at++;
		if (at >= begin && at < end)
			out += c;
	}
	return out;
}

/*
 * X's older interface writes "&", "<" and ">" as references, and whether
 * this one does is not known. A text in which one of them stands alone was
 * not escaped; one in which all are references was.
 */
static std::string unescape(const std::string &s)
{
	for (std::size_t i = 0; i < s.size(); i++) {
		if (s[i] == '<' || s[i] == '>')
			return s;
		if (s[i] == '&' && s.compare(i, 5, "&amp;") != 0 &&
		    s.compare(i, 4, "&lt;") != 0 &&
		    s.compare(i, 4, "&gt;") != 0)
			return s;
	}
	return html_decode(s);
}

/* X replaces links in a text by its own short ones; put them back. */
static std::string expand_links(std::string text, const json_object &o,
				const char *list)
{
	json_array links;

	if (!json_get(o, list, &links))
		return text;
	for (const auto &l : links) {
		json_object link;

		if (l.get(link) != simdjson::SUCCESS)
			continue;

		const std::string from = json_string(link, "/url");
		const std::string to = json_string(link, "/expanded_url");
		const std::size_t at = from.empty() || to.empty() ?
			std::string::npos : text.find(from);

		if (at != std::string::npos)
			text.replace(at, from.size(), to);
	}
	return text;
}

static void read_text(const json_object &o, post *out)
{
	static const char kLong[] = "/note_tweet/note_tweet_results/result";
	std::int64_t begin = 0, end = 0;
	json_object note;

	/* A long text is cut in "details", which does not say so. */
	if (json_get(o, "/note_tweet", &note)) {
		if (json_get(o, kLong, &note) &&
		    json_get(note, "/text", &out->text)) {
			out->text = expand_links(std::move(out->text), note,
						 "/entity_set/urls");
			return;
		}
		add_missing(out, "the rest of its text");
	}

	/* The range leaves out the link to the post's own media. */
	out->text = json_string(o, "/details/full_text");
	if (json_get(o, "/details/display_text_range/0", &begin) &&
	    json_get(o, "/details/display_text_range/1", &end))
		out->text = slice(out->text, begin, end);
	out->text = expand_links(unescape(out->text), o, "/url_entities");
}

/* "/1088x1920/" in the address of a video. */
static void read_size(const std::string &address, media_item *item)
{
	url u;

	if (!url::parse(address, &u))
		return;
	for (const std::string &s : u.segments()) {
		int width = 0, height = 0;
		char rest;

		if (std::sscanf(s.c_str(), "%5dx%5d%c", &width, &height,
				&rest) == 2) {
			item->width = width;
			item->height = height;
		}
	}
}

static void read_media(const json_object &m, post *out)
{
	const std::string type = json_string(m, "/type");
	std::int64_t width = 0, height = 0, best = -1;
	json_array variants;
	media_item item;
	url u;

	item.id = json_string(m, "/id_str");
	item.description = json_string(m, "/ext_alt_text");
	if (type == "photo") {
		if (!url::parse(json_string(m, "/media_url_https"), &u))
			return add_missing(out, "a photo without an address");
		/* The plain address is that of a smaller one. */
		item.url = "https://" + u.host() + u.path() + "?name=orig";
		if (json_get(m, "/original_info/width", &width) &&
		    json_get(m, "/original_info/height", &height)) {
			item.width = static_cast<int>(width);
			item.height = static_cast<int>(height);
		}
	} else if (type == "video" || type == "animated_gif") {
		item.type = media_type::video;
		if (!json_get(m, "/video_info/variants", &variants))
			return add_missing(out, "a video without an address");
		for (const auto &v : variants) {
			std::int64_t rate = 0;
			json_object o;

			if (v.get(o) != simdjson::SUCCESS ||
			    json_string(o, "/content_type") != "video/mp4")
				continue;
			json_get(o, "/bitrate", &rate);
			if (rate > best) {
				best = rate;
				item.url = json_string(o, "/url");
			}
		}
		if (item.url.empty())
			return add_missing(out, "a video without an address");
		read_size(item.url, &item);
	} else {
		return add_missing(out, "media of an unknown kind (" + type +
				   ")");
	}
	out->media.push_back(std::move(item));
}

static void read_post(const json_object &o, const std::string &id, post *out)
{
	static const char kUser[] = "/core/user_results/result";
	std::int64_t ms = 0;
	json_object user, other;
	json_array media;

	out->id = id;
	if (json_get(o, kUser, &user)) {
		out->author.id = json_string(user, "/rest_id");
		out->author.username = json_string(user, "/core/screen_name");
		out->author.name = json_string(user, "/core/name");
	}
	out->author.url = "https://x.com/" + (out->author.username.empty() ?
					      "i" : out->author.username);
	out->url = out->author.url + "/status/" + id;
	if (out->author.username.empty())
		out->author.url.clear();
	if (json_get(o, "/details/created_at_ms", &ms))
		out->created_at = ms / 1000;
	read_text(o, out);

	if (json_get(o, "/media_entities2", &media)) {
		for (const auto &m : media) {
			json_object item;

			if (m.get(item) == simdjson::SUCCESS)
				read_media(item, out);
		}
	}
	if (json_get(o, "/quoted_tweet_results", &other) ||
	    json_get(o, "/legacy/quoted_status_permalink", &other))
		add_missing(out, "the post that it quotes");
	if (json_get(o, "/legacy/retweeted_status_results", &other))
		add_missing(out, "the post that it shares");
	if (json_get(o, "/article", &other))
		add_missing(out, "the article that it holds");
}

static error read_answer(const std::string &body, const std::string &id,
			 post *out)
{
	json_document doc;
	json_object root, found, o;

	if (!doc.parse(body) ||
	    !doc.find([](const json_object &) { return true; }, &root) ||
	    !json_get(root, "/data/tweet_result_by_rest_id", &found) ||
	    json_string(found, "/rest_id") != id)
		return error(errc::layout_changed,
			     "X's answer is not as libsocial knows it");
	if (!json_get(found, "/result", &o))
		return error(errc::unavailable, "X has no such post: it is "
			     "deleted, or never was");

	std::string type = json_string(o, "/__typename");

	if (type == "TweetWithVisibilityResults" &&
	    json_get(o, "/tweet", &found)) {
		o = found;
		type = "Tweet";
	}
	if (type == "TweetUnavailable") {
		const std::string why = json_string(o, "/unavailable_reason");

		return error(why.find("LoggedOut") != std::string::npos ?
			     errc::login_required : errc::unavailable,
			     "X does not show this post to everyone (" + why +
			     ")");
	}
	/* A post that this one quotes has the same form. */
	if (type != "Tweet" || json_string(o, "/rest_id") != id)
		return error(errc::layout_changed,
			     "X answered with something else than the post");
	read_post(o, id, out);
	return error();
}

static error get_token(const call_context &ctx,
		       std::vector<http_header> headers, std::string *token)
{
	json_document doc;
	json_object o;
	page p;
	url u;

	url::parse(kGuest, &u);
	if (error e = ctx.http.post_page(u, headers, "", check_api, &p))
		return e;
	if (!doc.parse(p.body) ||
	    !doc.find([](const json_object &) { return true; }, &o) ||
	    !json_get(o, "/guest_token", token) || token->empty())
		return error(errc::layout_changed,
			     "X gave no token for a visitor");
	return error();
}

/* X says when its limit ends in a header of its own. */
static error with_reset(const error &e, const page &p)
{
	const std::string *reset = p.answer.header("x-rate-limit-reset");

	if (e.code() != errc::rate_limited || e.retry_after().count() != 0 ||
	    !reset || reset->empty() || reset->size() > 12 ||
	    reset->find_first_not_of("0123456789") != std::string::npos)
		return e;
	return error(e.code(), e.message(), time_until(std::stoll(*reset)));
}

/*
 * The two answers after which X's own page asks for a new token. Every
 * other refusal is one, and is taken as such.
 */
static bool is_token_expired(const page &p)
{
	json_document doc;
	json_object o;

	if ((p.answer.status != 401 && p.answer.status != 403) || !doc.parse(p.body))
		return false;
	return doc.find([&](const json_object &c) {
		std::int64_t code = 0;

		return json_get(c, "/code", &code) &&
		       code == (p.answer.status == 401 ? 32 : 239);
	}, &o);
}

static url query_url(const std::string &id)
{
	std::string variables = "{\"restId\":\"" + id +
				"\",\"withFocalTweet\":true";
	url u;

	for (const char *name : kSwitches)
		variables += ",\"__relay_internal__pv__" + std::string(name) +
			     "relayprovider\":false";
	url::parse("https://api.x.com/graphql/" + std::string(kQuery) +
		   "?variables=" + url_encode(variables + "}"), &u);
	return u;
}

error x_module::fetch(const call_context &ctx, const url &link,
		      post *out) const
{
	std::vector<http_header> headers = ctx.headers;
	std::string id;

	parse_link(link, &id);
	headers.push_back({ "Authorization", "Bearer " + std::string(kKey) });

	for (int attempt = 0;; attempt++) {
		std::vector<http_header> all = headers;
		page p;

		if (ctx.state.token.empty()) {
			if (error e = get_token(ctx, headers, &ctx.state.token))
				return e;
		}
		all.push_back({ "x-guest-token", ctx.state.token });

		const error e = ctx.http.get_page(query_url(id), all,
						  check_api, &p);

		if (!e)
			return read_answer(p.body, id, out);
		if (is_token_expired(p)) {
			ctx.state.token.clear();
			if (attempt == 0)
				continue;
		}
		/* The query has gone, or wants other switches. */
		if (p.answer.status == 400 || p.answer.status == 404 ||
		    p.answer.status == 422)
			return error(errc::layout_changed, "X does not know "
				     "libsocial's query any more: " +
				     e.message());
		return with_reset(e, p);
	}
}

} /* namespace libsocial */
