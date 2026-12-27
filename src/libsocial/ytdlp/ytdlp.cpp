// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 */
#include <libsocial/util/process.hpp>
#include <libsocial/ytdlp/ytdlp.hpp>

#include <unistd.h>

#include <algorithm>
#include <string_view>

extern char **environ;

namespace libsocial {

bool has_ytdlp(void) noexcept
{
	return true;
}

static bool is_name(const std::string &s)
{
	return !s.empty() && s.find('=') == std::string::npos;
}

static error make_environment(const ytdlp_options &o,
			      std::vector<std::string> *out)
{
	std::map<std::string, std::string> set = o.environment;
	std::vector<std::string> unset = o.unset_environment;

	/*
	 * Not with --proxy, since every user of the machine can read the
	 * arguments of a program, and this may hold a password. It replaces
	 * all that the environment says about proxies, as --proxy does.
	 */
	if (!o.proxy.empty()) {
		for (const char *name : { "http_proxy", "https_proxy",
					  "all_proxy" })
			set[name] = o.proxy;
		for (const char *name : { "HTTP_PROXY", "HTTPS_PROXY",
					  "ALL_PROXY", "no_proxy",
					  "NO_PROXY" }) {
			set.erase(name);
			unset.push_back(name);
		}
	}
	for (const auto &[name, value] : set) {
		if (!is_name(name))
			return error(errc::invalid_argument, "\"" + name +
				     "\" is no name of a variable");
		out->push_back(name + "=" + value);
	}
	if (!o.inherit_environment)
		return error();
	for (char **v = environ; v && *v; v++) {
		const std::string variable = *v;
		const std::string name = variable.substr(
			0, variable.find('='));

		if (set.count(name) == 0 &&
		    std::find(unset.begin(), unset.end(), name) == unset.end())
			out->push_back(variable);
	}
	return error();
}

static error make_arguments(const ytdlp_call &call,
			    std::vector<std::string> *out)
{
	const ytdlp_options &o = call.options;
	const std::pair<const char *, const std::string &> fields[] = {
		{ "--format", o.format },
		{ "--cookies", o.cookies },
		{ "--js-runtimes", o.js_runtime },
		{ "--ffmpeg-location", o.ffmpeg },
		{ "--cache-dir", o.cache_directory },
	};

	/* What follows it would no longer be read as options. */
	if (std::find(o.arguments.begin(), o.arguments.end(), "--") !=
	    o.arguments.end())
		return error(errc::invalid_argument,
			     "\"--\" among the arguments for yt-dlp");

	if (!o.use_config)
		out->push_back("--ignore-config");
	out->insert(out->end(), { "--color", "never" });
	for (const auto &[name, value] : fields) {
		if (!value.empty())
			out->insert(out->end(), { name, value });
	}
	for (const auto *more : { &call.defaults, &o.arguments,
				  &call.arguments })
		out->insert(out->end(), more->begin(), more->end());
	return error();
}

/*
 * yt-dlp tells its failures apart in words only. Most of those about a video
 * are YouTube's own. The first row that fits counts.
 */
static const struct {
	const char	*words;
	errc		code;
} kFailures[] = {
	{ "Requested format is not available", errc::program_failed },
	{ "rate-limited", errc::rate_limited },
	{ "HTTP Error 429", errc::rate_limited },
	{ "not a bot", errc::login_required },
	{ "captcha challenge", errc::login_required },
	{ "confirm your age", errc::login_required },
	{ "Private video", errc::unavailable },
	{ "members-only", errc::unavailable },
	{ "Join this channel", errc::unavailable },
	{ "requires payment", errc::unavailable },
	{ "DRM protected", errc::unavailable },
	{ "in your country", errc::unavailable },
	{ "Video unavailable", errc::unavailable },
	{ "This video is unavailable", errc::unavailable },
	{ "This video is not available", errc::unavailable },
	{ "This video isn't available", errc::unavailable },
	{ "no longer available", errc::unavailable },
	{ "has been removed", errc::unavailable },
	{ "been terminated", errc::unavailable },
	{ "This live event will begin", errc::unavailable },
	{ "Premieres in", errc::unavailable },
	{ "Sign in", errc::login_required },
	{ "sign in", errc::login_required },
	{ "Unsupported URL", errc::unsupported_url },
	{ "CERTIFICATE_VERIFY_FAILED", errc::tls_failed },
	{ "timed out", errc::timed_out },
	{ "HTTP Error", errc::http_status },
	{ "Failed to resolve", errc::network_failed },
	{ "name resolution", errc::network_failed },
	{ "Connection refused", errc::network_failed },
	{ "Connection reset", errc::network_failed },
	{ "Network is unreachable", errc::network_failed },
	{ "Unable to connect to proxy", errc::network_failed },
	{ "No space left", errc::io_failed },
	{ "Permission denied", errc::io_failed },
	{ "please report this issue", errc::layout_changed },
	{ "no such option", errc::invalid_argument },
};

/* The last line that begins so, without that; empty when there is none. */
static std::string last_line_after(std::string_view text,
				   std::string_view start)
{
	std::string out;

	while (!text.empty()) {
		const std::size_t end = text.find('\n');
		const std::string_view line = text.substr(0, end);

		if (line.substr(0, start.size()) == start)
			out = line.substr(start.size());
		text.remove_prefix(end == std::string_view::npos ?
				   text.size() : end + 1);
	}
	return out;
}

error ytdlp_failure(const std::string &errors)
{
	std::string what = last_line_after(errors, "ERROR: ");

	if (what.empty())
		what = last_line_after(errors, "yt-dlp: error: ");
	if (what.empty()) {
		/* A yt-dlp that does not work says so in its last line. */
		std::string said = errors;

		said.erase(said.find_last_not_of("\r\n") + 1);
		said.erase(0, said.rfind('\n') + 1);
		return error(errc::program_failed, "yt-dlp failed: " +
			     (said.empty() ? "it does not say why" : said));
	}

	errc code = errc::program_failed;

	for (const auto &f : kFailures) {
		if (what.find(f.words) != std::string::npos) {
			code = f.code;
			break;
		}
	}
	/* Advice for people who type commands. */
	what.erase(std::min(what.find(" Use --cookies"), what.size()));
	return error(code, "yt-dlp: " + what);
}

error call_ytdlp(const ytdlp_call &call, ytdlp_result *out)
{
	process_request req;
	process_result res;

	*out = ytdlp_result();
	req.program = call.options.path;
	req.timeout = call.timeout;
	req.max_output = call.max_output;
	req.on_error_line = call.options.log;
	req.watch = call.watch;
	if (error e = make_environment(call.options, &req.environment))
		return e;
	if (error e = make_arguments(call, &req.arguments))
		return e;

	const error e = run_process(req, &res);

	out->status = res.status;
	out->output = std::move(res.output);
	out->errors = std::move(res.errors);
	if (e)
		return e;
	return out->status > 0 ? ytdlp_failure(out->errors) : error();
}

error run_ytdlp(const ytdlp_options &options,
		const std::vector<std::string> &arguments, ytdlp_result *out)
{
	ytdlp_result ignored;
	ytdlp_call call = { options, {}, arguments };

	call.timeout = options.timeout;
	return call_ytdlp(call, out ? out : &ignored);
}

error ytdlp_version(const ytdlp_options &options, std::string *out)
{
	ytdlp_result res;

	if (!out)
		return error(errc::invalid_argument, "no string to fill");
	if (error e = run_ytdlp(options, { "--version" }, &res))
		return e;
	res.output.erase(res.output.find_last_not_of(" \r\n") + 1);
	if (res.output.empty() ||
	    res.output.find('\n') != std::string::npos)
		return error(errc::program_failed, options.path +
			     " does not answer like yt-dlp");
	*out = std::move(res.output);
	return error();
}

} /* namespace libsocial */
