// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/platform/youtube/youtube.hpp>
#include <libsocial/util/json.hpp>
#include <libsocial/ytdlp/ytdlp.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace libsocial {

/* Two addresses that look like those of a video have words of this length. */
static bool is_video_id(const std::string &s)
{
	return s.size() == 11 && s != "videoseries" && s != "live_stream" &&
	       std::all_of(s.begin(), s.end(), [](char c) {
		return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
		       (c >= 'A' && c <= 'Z') || c == '-' || c == '_';
	});
}

static bool parse_link(const url &u, std::string *id)
{
	static const char *const kHosts[] = {
		"youtube.com", "www.youtube.com", "m.youtube.com",
		"music.youtube.com", "youtube-nocookie.com",
		"www.youtube-nocookie.com",
	};
	static const char *const kWords[] = {
		"shorts", "live", "embed", "v", "e",
	};
	const std::vector<std::string> path = u.segments();
	const auto is_one_of = [](const std::string &s, const auto &all) {
		return std::any_of(std::begin(all), std::end(all),
				   [&](const char *a) { return s == a; });
	};
	std::string found;

	if (u.host() == "youtu.be" || u.host() == "www.youtu.be") {
		if (path.size() == 1)
			found = path[0];
	} else if (is_one_of(u.host(), kHosts)) {
		if (path.size() == 1 && path[0] == "watch")
			u.parameter("v", &found);
		else if (path.size() == 2 && is_one_of(path[0], kWords))
			found = path[1];
	}
	if (!is_video_id(found))
		return false;
	*id = std::move(found);
	return true;
}

bool youtube_module::takes(const url &link) const
{
	std::string id;

	return parse_link(link, &id);
}

error youtube_module::check_media(const url &u) const
{
	return error(errc::refused_host, "media of YouTube are for yt-dlp to "
		     "download, not from " + u.host());
}

static std::string address_of(const std::string &id)
{
	return "https://www.youtube.com/watch?v=" + id;
}

static std::string in_seconds(std::chrono::milliseconds t)
{
	std::string rest = std::to_string(1000 + t.count() % 1000);

	return std::to_string(t.count() / 1000) + "." + rest.substr(1);
}

/*
 * What is asked for in the same way when a video is fetched and when it is
 * saved, so that it is the same file.
 */
static ytdlp_call make_call(const client_options &o)
{
	ytdlp_call call = { o.ytdlp, {}, {} };

	call.defaults = { "--merge-output-format", "mp4/mkv" };
	/* yt-dlp's own choice for files that play everywhere, "-t mp4". */
	if (!o.largest_video)
		call.defaults.insert(call.defaults.end(), {
			"--format-sort", "vcodec:h264,lang,quality,res,fps,"
			"hdr:12,acodec:aac" });
	call.arguments = { "--no-playlist" };
	if (o.stall_timeout.count() > 0)
		call.arguments.insert(call.arguments.end(), {
			"--socket-timeout", in_seconds(o.stall_timeout) });
	if (o.request_interval.count() > 0)
		call.arguments.insert(call.arguments.end(), {
			"--sleep-requests", in_seconds(o.request_interval) });
	return call;
}

/* Runs a call that sends requests to YouTube. */
static error ask(const call_context &ctx, const ytdlp_call &call,
		 ytdlp_result *out)
{
	ctx.state.pacer.wait(ctx.options.request_interval);

	const error e = call_ytdlp(call, out);

	/* The next one waits from the end of this one on. */
	ctx.state.pacer.wait(std::chrono::milliseconds(0));
	return e;
}

static bool is_there(const json_object &o, const char *codec)
{
	const std::string c = json_string(o, codec);

	return !c.empty() && c != "none";
}

static void read_media(const json_object &o, const std::string &id,
		       media_item *m)
{
	json_array parts;
	json_object picture = o;
	bool seen = false;
	std::int64_t n = 0;

	m->id = id;
	/* Picture and sound that yt-dlp would join; the first of each. */
	if (json_get(o, "/requested_formats", &parts)) {
		for (const auto &part : parts) {
			json_object p;

			if (part.get(p) != simdjson::SUCCESS)
				continue;
			if (!is_there(p, "/vcodec")) {
				if (m->sound_url.empty())
					m->sound_url = json_string(p, "/url");
			} else if (!seen) {
				picture = p;
				seen = true;
			}
		}
	}
	m->url = json_string(picture, "/url");
	m->type = json_string(picture, "/vcodec") == "none" ?
		media_type::audio : media_type::video;
	if (json_get(picture, "/width", &n) && n > 0 && n < 100000)
		m->width = static_cast<int>(n);
	if (json_get(picture, "/height", &n) && n > 0 && n < 100000)
		m->height = static_cast<int>(n);
}

static error read_info(const std::string &json, const std::string &id,
		       post *out)
{
	json_document doc;
	json_object o;
	media_item m;

	if (!doc.parse(json) ||
	    !doc.find([](const json_object &) { return true; }, &o) ||
	    json_string(o, "/id") != id)
		return error(errc::program_failed, "yt-dlp did not describe "
			     "the video " + id);

	const std::string live = json_string(o, "/live_status");
	const std::string handle = json_string(o, "/uploader_id");

	if (live == "is_live" || live == "is_upcoming")
		return error(errc::unavailable, "the video " + id + " is live "
			     "or has yet to begin; it can be had when it is "
			     "over");
	out->id = id;
	out->url = address_of(id);
	out->title = json_string(o, "/title");
	out->text = json_string(o, "/description");
	json_get(o, "/timestamp", &out->created_at);
	out->author.id = json_string(o, "/channel_id");
	out->author.name = json_string(o, "/channel");
	if (out->author.name.empty())
		out->author.name = json_string(o, "/uploader");
	if (handle.size() > 1 && handle[0] == '@')
		out->author.username = handle.substr(1);
	out->author.url = json_string(o, "/uploader_url");
	if (out->author.url.empty())
		out->author.url = json_string(o, "/channel_url");
	if (out->title.empty())
		add_missing(out, "the title");
	if (live == "post_live")
		add_missing(out, "what YouTube has not processed yet of the "
			    "stream");

	read_media(o, id, &m);
	if (m.url.empty())
		return error(errc::program_failed,
			     "yt-dlp names no file of the video " + id);
	out->media.push_back(std::move(m));
	return error();
}

/* The last line that begins so. Arguments may make yt-dlp print more. */
static std::string last_line(const std::string &text, const std::string &start)
{
	std::string out;

	for (std::size_t at = 0, end; at < text.size(); at = end + 1) {
		end = std::min(text.find('\n', at), text.size());
		if (text.compare(at, start.size(), start) == 0)
			out = text.substr(at, end - at);
	}
	return out;
}

error youtube_module::fetch(const call_context &ctx, const url &link,
			    post *out) const
{
	ytdlp_call call = make_call(ctx.options);
	ytdlp_result res;
	std::string id;

	parse_link(link, &id);
	call.timeout = ctx.options.ytdlp.timeout;
	call.arguments.insert(call.arguments.end(), {
		"--dump-single-json", "--", address_of(id) });
	ctx.state.info = ytdlp_info();
	if (error e = ask(ctx, call, &res))
		return e;

	std::string json = last_line(res.output, "{");

	if (error e = read_info(json, id, out))
		return e;
	ctx.state.info = { id, std::move(json) };
	return error();
}

/* What yt-dlp is told about a video, beside the video. */
static const char kInfoFile[] = "info.json";

namespace {

/* Looks after a directory that yt-dlp writes to. */
class growth_watch {
public:
	growth_watch(std::string directory, const client_options &o) :
		directory_(std::move(directory)), options_(o)
	{
	}

	error operator()(void);

private:
	using clock = std::chrono::steady_clock;

	const std::string	directory_;
	const client_options	&options_;
	std::uint64_t		size_ = 0;
	clock::time_point	grown_ = clock::now();
};

} /* namespace */

static error too_large(const client_options &o)
{
	return error(errc::too_large, "the video has more than " +
		     std::to_string(o.max_media_size) + " bytes");
}

error growth_watch::operator()(void)
{
	const std::chrono::milliseconds limit = options_.ytdlp.timeout;
	const clock::time_point now = clock::now();
	std::uint64_t all = 0;
	std::error_code e;

	/* Files come and go meanwhile, so errors mean nothing. */
	for (fs::directory_iterator i(directory_, e), end; !e && i != end;
	     i.increment(e)) {
		std::error_code gone;
		const std::uintmax_t size = i->file_size(gone);

		if (gone || i->path().filename() == kInfoFile)
			continue;
		if (size > options_.max_media_size)
			return too_large(options_);
		all += size;
	}
	if (all != size_) {
		size_ = all;
		grown_ = now;
	}
	if (limit.count() > 0 && now - grown_ >= limit)
		return error(errc::timed_out, "yt-dlp has written nothing "
			     "for " + std::to_string(limit.count()) + " ms");
	return error();
}

/* "%" begins a field in yt-dlp's names of files. */
static std::string output_template(const std::string &start)
{
	std::string out;

	for (char c : start)
		out += c == '%' ? "%%" : std::string(1, c);
	return out + "%(ext)s";
}

/* With what fetch() was told about the video, or anew without that. */
static error download_with(const call_context &ctx, const std::string &id,
			   const std::string &directory,
			   const std::string *info, std::string *path)
{
	const std::string start = fs::absolute(directory).string() + "/media.";
	const std::string info_file = directory + "/" + kInfoFile;
	const client_options &o = ctx.options;
	ytdlp_call call = make_call(o);
	ytdlp_result res;

	call.watch = growth_watch(directory, o);
	call.arguments.insert(call.arguments.end(), {
		"--no-simulate", "--no-quiet", "--no-progress",
		"--max-filesize", std::to_string(o.max_media_size),
		"--output", output_template(start),
		"--print", "after_move:filepath" });
	if (info) {
		std::ofstream file(info_file, std::ios::binary);

		file << *info;
		if (!file.flush())
			return error(errc::io_failed, "cannot write to " +
				     info_file);
		call.arguments.insert(call.arguments.end(), {
			"--load-info-json", info_file });
		if (error e = call_ytdlp(call, &res))
			return e;
	} else {
		call.arguments.insert(call.arguments.end(), {
			"--", address_of(id) });
		if (error e = ask(ctx, call, &res))
			return e;
	}

	*path = last_line(res.output, start);
	if (path->find('/', start.size()) != std::string::npos)
		path->clear();
	if (!path->empty())
		return error();
	/* yt-dlp is content with that. */
	if (res.output.find("larger than max-filesize") != std::string::npos)
		return too_large(o);
	return error(errc::program_failed, "yt-dlp made no file of the video " +
		     id + "; an argument may keep it from that");
}

error youtube_module::download(const call_context &ctx, const media_item &item,
			       const std::string &directory,
			       std::string *path) const
{
	if (!is_video_id(item.id))
		return error(errc::invalid_argument,
			     "a media item without the ID of a video");
	if (ctx.state.info.id == item.id) {
		const error e = download_with(ctx, item.id, directory,
					      &ctx.state.info.json, path);

		/* The addresses in it work for some hours only. */
		if (e.code() != errc::http_status)
			return e;
		ctx.state.info = ytdlp_info();
	}
	return download_with(ctx, item.id, directory, nullptr, path);
}

} /* namespace libsocial */
