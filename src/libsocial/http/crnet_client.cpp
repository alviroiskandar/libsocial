// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The crnet backend: one exchange per call, made by Chromium's network
 * stack on a thread of its own, from which the calling thread takes the
 * body piece by piece. What that stack would do by itself beyond the
 * exchange is off or kept from the network (docs/design.md section 4, The
 * crnet backend).
 */
#include <libsocial/http/crnet_client.hpp>

#include <crnet/crnet.h>

#include <arpa/inet.h>
#include <dlfcn.h>
#include <signal.h>
#include <unistd.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace libsocial {

namespace {

/* What is used of crnet, without the "crnet_" that all names begin with. */
#define CRNET_FUNCTIONS(X)						\
	X(client_config_free)						\
	X(client_config_new)						\
	X(client_config_set_cookies)					\
	X(client_config_set_host_rules)					\
	X(client_config_set_ignore_ip_address_changes)			\
	X(client_config_set_proxy)					\
	X(client_config_set_proxy_bypass)				\
	X(client_free)							\
	X(client_new)							\
	X(default_sec_ch_ua)						\
	X(default_user_agent)						\
	X(request_free)							\
	X(request_new)							\
	X(request_set_body)						\
	X(request_set_connect_timeout)					\
	X(request_set_header)						\
	X(request_set_max_redirects)					\
	X(request_set_mode)						\
	X(request_set_priority)						\
	X(request_set_proxy)						\
	X(request_set_response_stream)					\
	X(request_set_timeout)						\
	X(response_error_string)					\
	X(response_header)						\
	X(response_header_at)						\
	X(response_header_count)					\
	X(response_remote_address)					\
	X(response_status)						\
	X(start)							\
	X(strerror)							\
	X(transfer_free)						\
	X(transfer_read)						\
	X(transfer_response)						\
	X(transfer_wait_response)

/*
 * The functions of libcrnet.so, which is loaded for the first client and
 * stays, since its threads run until the process ends.
 *
 * It is not linked, because it would not work then: Chromium has a close()
 * of its own that looks for the C library's among the libraries after its
 * own, and in a program that is linked to libsocial, but not to crnet, the
 * C library comes before it. A library that is loaded has a list of its
 * own to look in, which begins with itself.
 */
struct crnet_library {
	crnet_library(void);

#define X(name) decltype(&crnet_##name) name = nullptr;
	CRNET_FUNCTIONS(X)
#undef X
	bool	complete = false;
};

const crnet_library &crnet(void)
{
	static const crnet_library library;

	return library;
}

struct crnet_free_handle {
	void operator()(crnet_client_config *c) const
	{
		crnet().client_config_free(c);
	}
	void operator()(crnet_client *c) const { crnet().client_free(c); }
	void operator()(crnet_request *r) const { crnet().request_free(r); }
	/* Ends the transfer if it still runs, and waits until it has. */
	void operator()(crnet_transfer *t) const { crnet().transfer_free(t); }
};

template <typename T>
using handle = std::unique_ptr<T, crnet_free_handle>;

using std::chrono::milliseconds;

class crnet_http_client : public http_client {
public:
	explicit crnet_http_client(handle<crnet_client> client):
		client_(std::move(client)), pid_(getpid()),
		buffer_(64 * 1024)
	{
	}

	~crnet_http_client(void) override
	{
		/* crnet would wait for threads that a fork left behind. */
		if (forked())
			client_.release();
	}

	error send(const http_request &req, http_sink &body,
		   http_response *res) override;

private:
	bool forked(void) const { return getpid() != pid_; }

	/* Kept, and its open connections with it. */
	handle<crnet_client>	client_;
	const pid_t		pid_;
	std::vector<char>	buffer_;
};

/* Which threads get the program's signals is the program's to decide. */
class signals_blocked {
public:
	signals_blocked(void)
	{
		sigset_t all;

		sigfillset(&all);
		pthread_sigmask(SIG_SETMASK, &all, &before_);
	}

	~signals_blocked(void)
	{
		pthread_sigmask(SIG_SETMASK, &before_, nullptr);
	}

	signals_blocked(const signals_blocked &) = delete;
	signals_blocked &operator=(const signals_blocked &) = delete;

private:
	sigset_t	before_;
};

} /* namespace */

crnet_library::crnet_library(void)
{
	void *const file = dlopen(LIBSOCIAL_CRNET_SONAME, RTLD_NOW |
				  RTLD_LOCAL | RTLD_NODELETE);

	if (!file)
		return;
	complete = true;
#define X(name)								\
	name = reinterpret_cast<decltype(name)>(			\
		dlsym(file, "crnet_" #name));				\
	complete = complete && name;
	CRNET_FUNCTIONS(X)
#undef X
}

static std::string lower(std::string_view s)
{
	std::string out(s);

	for (char &c : out) {
		if (c >= 'A' && c <= 'Z')
			c = static_cast<char>(c - 'A' + 'a');
	}
	return out;
}

static bool starts_with(std::string_view s, std::string_view prefix)
{
	return s.substr(0, prefix.size()) == prefix;
}

static bool ends_with(std::string_view s, std::string_view suffix)
{
	return s.size() >= suffix.size() &&
		s.substr(s.size() - suffix.size()) == suffix;
}

/* What stands between "://" and the path of a URL that has a "://". */
static std::string_view authority_of(std::string_view url)
{
	url.remove_prefix(url.find("://") + 3);
	return url.substr(0, url.find_first_of("/?#"));
}

/*
 * Splits "user:password@host:port", all but the host optional. An IPv6
 * address comes without its brackets.
 */
static void split_authority(std::string_view authority, std::string *host,
			    std::string *port)
{
	authority.remove_prefix(authority.rfind('@') + 1);

	const bool ipv6 = starts_with(authority, "[");
	const std::size_t end = std::min(authority.size(),
					 authority.find(ipv6 ? ']' : ':'));

	*host = lower(authority.substr(ipv6, end - ipv6));
	authority.remove_prefix(end);
	authority.remove_prefix(std::min(authority.size(),
					 authority.find(':')));
	*port = std::string(authority.substr(!authority.empty()));
}

/* ------------------------------------------------------------------ */
/* The proxy, as curl takes it from the environment                    */
/* ------------------------------------------------------------------ */

/* An empty variable is one that is not set. */
static std::string env(const std::string &name)
{
	const char *value = std::getenv(name.c_str());

	return value ? value : "";
}

/* Whether the address is the other one, or in its network, "10.0.0.0/8". */
static bool address_within(const std::string &address, std::string network)
{
	const std::size_t slash = network.find('/');
	const int family = address.find(':') == std::string::npos ? AF_INET :
		AF_INET6;
	unsigned char a[16], b[16];
	int bits = family == AF_INET ? 32 : 128;

	if (slash != std::string::npos) {
		const std::string length = network.substr(slash + 1);

		if (length.empty() || length.size() > 3 ||
		    length.find_first_not_of("0123456789") !=
		    std::string::npos || std::stoi(length) > bits)
			return false;
		bits = std::stoi(length);
		network.resize(slash);
	}
	if (inet_pton(family, address.c_str(), a) != 1 ||
	    inet_pton(family, network.c_str(), b) != 1 ||
	    std::memcmp(a, b, static_cast<std::size_t>(bits / 8)))
		return false;
	if (bits % 8 == 0)
		return true;

	const int mask = 0xff00 >> bits % 8;

	return (a[bits / 8] & mask) == (b[bits / 8] & mask);
}

/* Each entry is a host with all below it, an address or a network. */
static bool in_no_proxy(std::string host, const std::string &list)
{
	const char *const kSeparators = ", ";

	if (list == "*")
		return true;
	if (ends_with(host, "."))
		host.pop_back();

	const bool address = address_within(host, host);

	for (std::size_t at = 0, end; at < list.size(); at = end) {
		at = list.find_first_not_of(kSeparators, at);
		if (at == std::string::npos)
			break;
		end = std::min(list.find_first_of(kSeparators, at),
			       list.size());

		std::string entry = lower(list.substr(at, end - at));

		if (starts_with(entry, ".") || starts_with(entry, "["))
			entry.erase(0, 1);
		if (ends_with(entry, ".") || ends_with(entry, "]"))
			entry.pop_back();
		if (address ? address_within(host, entry) :
		    !entry.empty() && (host == entry ||
				       ends_with(host, "." + entry)))
			return true;
	}
	return false;
}

/*
 * What crnet is to be given for the URL: "direct://", or a proxy. An error
 * when the environment names one that crnet cannot use as curl would.
 */
static error proxy_for(const std::string &scheme, const std::string &host,
		       std::string *out)
{
	std::string no_proxy = env("no_proxy");
	std::string proxy = env(scheme + "_proxy");

	*out = "direct://";
	/*
	 * Not HTTP_PROXY: in a CGI program that is the "Proxy" header of
	 * whoever sent the request.
	 */
	if (proxy.empty() && scheme == "https")
		proxy = env("HTTPS_PROXY");
	if (proxy.empty())
		proxy = env("all_proxy");
	if (proxy.empty())
		proxy = env("ALL_PROXY");
	if (no_proxy.empty())
		no_proxy = env("NO_PROXY");
	if (proxy.empty() || in_no_proxy(host, no_proxy))
		return error();

	if (proxy.find("://") == std::string::npos)
		proxy.insert(0, "http://");

	const std::size_t colon = proxy.find("://");
	const std::string type = lower(proxy.substr(0, colon));
	const std::string_view authority = authority_of(proxy);
	std::string at, port;

	split_authority(authority, &at, &port);
	/* The name would be looked up here, which "4a" is there to avoid. */
	if (type == "socks4a")
		return error(errc::network_failed, "crnet cannot leave names "
			     "to a socks4a proxy, which the environment names");
	/* crnet 0.36 forgets that port and takes the default one. */
	if (type != "http" && std::atoi(port.c_str()) == 80)
		return error(errc::network_failed, "crnet reaches only http "
			     "proxies at port 80, and the environment names "
			     "another one there");
	/* curl's default; Chromium's is 80. */
	if (type == "http" && port.empty())
		proxy.insert(colon + 3 + authority.size(), ":1080");
	if (type == "socks")
		proxy.replace(0, colon, "socks4");
	*out = proxy;
	return error();
}

/* ------------------------------------------------------------------ */
/* The request                                                         */
/* ------------------------------------------------------------------ */

/*
 * Chrome's own User-Agent, on any system. That of another browser made of
 * Chromium goes on after "Safari/".
 */
static bool names_chrome(const std::string &user_agent)
{
	return user_agent.find(" Chrome/") != std::string::npos &&
		ends_with(user_agent, " Safari/537.36");
}

/* The User-Agent with the version of the Chrome that crnet is made of. */
static std::string with_own_version(std::string user_agent)
{
	const std::string_view own = crnet().default_user_agent();
	const std::string_view name = " Chrome/";
	const std::size_t from = own.find(name);
	const std::size_t at = user_agent.find(name);

	if (from == std::string_view::npos)
		return user_agent;

	const std::string_view version = own.substr(from,
		own.find(' ', from + 1) - from);

	return user_agent.replace(at, user_agent.find(' ', at + 1) - at,
				  version);
}

/*
 * Several headers of a name, in lower case, as one, which means the same.
 * False when there is none.
 */
static bool joined(const std::vector<http_header> &headers,
		   const std::string &name, std::string *out)
{
	bool found = false;

	out->clear();
	for (const http_header &h : headers) {
		if (lower(h.name) != name)
			continue;
		if (found)
			*out += name == "cookie" ? "; " : ", ";
		*out += h.value;
		found = true;
	}
	return found;
}

/*
 * crnet's raw mode adds none of a browser's headers, but Chromium itself
 * does add two, which are taken away unless the caller has them.
 */
static bool set_headers(crnet_request *r, const std::vector<http_header> &hs)
{
	std::string value;

	if (!joined(hs, "accept-language", &value))
		crnet().request_set_header(r, "Accept-Language", nullptr);
	if (!joined(hs, "user-agent", &value))
		crnet().request_set_header(r, "User-Agent", nullptr);

	const bool chrome = names_chrome(value);

	for (const http_header &h : hs) {
		const std::string name = lower(h.name);

		joined(hs, name, &value);
		/*
		 * The handshake is that of one version of Chrome. Another
		 * one in the headers would give both away as made up.
		 */
		if (chrome && name == "user-agent")
			value = with_own_version(value);
		else if (chrome && name == "sec-ch-ua")
			value = crnet().default_sec_ch_ua();
		/* As Chrome asks for what a person opens. */
		else if (name == "sec-fetch-mode" && value == "navigate")
			crnet().request_set_priority(r, CRNET_PRIORITY_HIGHEST);
		if (crnet().request_set_header(r, h.name.c_str(),
					       value.c_str()) != CRNET_OK)
			return false;
	}
	return true;
}

static std::uint64_t limit(milliseconds ms)
{
	return ms.count() > 0 ? static_cast<std::uint64_t>(ms.count()) : 0;
}

static error make_request(const http_request &req, const std::string &proxy,
			  handle<crnet_request> *out)
{
	const bool post = req.method == http_method::post;
	handle<crnet_request> r(crnet().request_new(post ? "POST" : "GET",
						    req.url.c_str()));

	if (!r)
		return error(errc::invalid_url, "not a URL that crnet takes");
	if (!set_headers(r.get(), req.headers))
		return error(errc::invalid_argument,
			     "crnet refuses a request header");
	/* Not with the value, which may hold a password. */
	if (crnet().request_set_proxy(r.get(), proxy.c_str()) != CRNET_OK)
		return error(errc::network_failed, "crnet cannot use the proxy "
			     "that the environment names");
	if (crnet().request_set_mode(r.get(), CRNET_MODE_RAW) != CRNET_OK ||
	    crnet().request_set_max_redirects(r.get(), 0) != CRNET_OK ||
	    crnet().request_set_response_stream(r.get(), 1) != CRNET_OK ||
	    crnet().request_set_connect_timeout(
		r.get(), limit(req.connect_timeout)) != CRNET_OK ||
	    crnet().request_set_timeout(
		r.get(), limit(req.total_timeout)) != CRNET_OK ||
	    (post && crnet().request_set_body(r.get(), req.body.data(),
					      req.body.size()) != CRNET_OK))
		return error(errc::internal, "crnet refuses a request");
	*out = std::move(r);
	return error();
}

/* ------------------------------------------------------------------ */
/* The answer                                                          */
/* ------------------------------------------------------------------ */

/*
 * What ended the transfer, or the wait for it: then it still runs, and its
 * response is not to be read. Chromium's names of the errors are used,
 * "net::ERR_...", since crnet.h does not have its numbers.
 */
static error failure_of(int rc, const crnet_transfer *t)
{
	if (rc == CRNET_E_TIMEOUT)
		return error(errc::timed_out, "the server took too long");

	const crnet_response *res = crnet().transfer_response(t);
	const std::string name = res ? crnet().response_error_string(res) : "";
	const std::string text = "crnet: " +
		(name.empty() ? crnet().strerror(rc) : name);
	auto has = [&](const char *part) {
		return name.find(part) != std::string::npos;
	};

	if (rc != CRNET_E_NET)
		return error(errc::internal, text);
	if (has("TIMED_OUT"))
		return error(errc::timed_out, text);
	if (has("CERT") || has("SSL_") || has("ECH_") || has("TLS"))
		return error(errc::tls_failed, text);
	return error(errc::network_failed, text);
}

static error read_answer(const crnet_response *from, http_response *res)
{
	const std::size_t n = crnet().response_header_count(from);

	/*
	 * Chromium turns http into https by itself where it knows that the
	 * host wants it, with a redirect that no server has sent.
	 */
	if (!*crnet().response_remote_address(from) &&
	    crnet().response_header(from, "Non-Authoritative-Reason"))
		return error(errc::network_failed, "crnet asks this host over "
			     "https only");
	for (std::size_t i = 0; i < n; i++) {
		const char *name = "", *value = "";

		crnet().response_header_at(from, i, &name, &value);
		res->headers.push_back({ name, value });
	}
	res->status = crnet().response_status(from);
	return error();
}

error crnet_http_client::send(const http_request &req, http_sink &body,
			      http_response *res)
{
	const std::string scheme = lower(req.url.substr(0,
						req.url.find("://")));
	const std::uint64_t stall = limit(req.stall_timeout);
	std::string host, port, proxy;
	handle<crnet_request> r;

	*res = http_response();
	if (forked())
		return error(errc::internal, "crnet does not work in a "
			     "process forked from the one that set it up");
	/* crnet would take WebSockets as well. */
	if (scheme != "http" && scheme != "https")
		return error(errc::invalid_url,
			     "neither an http nor an https URL");
	split_authority(authority_of(req.url), &host, &port);
	if (error e = proxy_for(scheme, host, &proxy))
		return e;
	if (error e = make_request(req, proxy, &r))
		return e;

	const handle<crnet_transfer> t(crnet().start(client_.get(), r.get(),
						     nullptr, nullptr));

	if (!t)
		return error(errc::internal, "crnet starts no transfer");

	/* Connecting has a limit of its own, after which nothing arrives. */
	int rc = crnet().transfer_wait_response(t.get(), !stall ? UINT64_MAX :
					stall + limit(req.connect_timeout));

	if (rc != CRNET_OK)
		return failure_of(rc, t.get());
	if (error e = read_answer(crnet().transfer_response(t.get()), res))
		return e;

	/* crnet stops reading from the network when 1 MiB waits here. */
	for (;;) {
		std::size_t size = 0;

		rc = crnet().transfer_read(t.get(), buffer_.data(),
					   buffer_.size(), &size,
					   stall ? stall : UINT64_MAX);
		if (rc != CRNET_OK)
			return failure_of(rc, t.get());
		if (size == 0)
			return error();
		if (error e = body.write(buffer_.data(), size))
			return e;
	}
}

/* ------------------------------------------------------------------ */

/*
 * A server's certificate may name an address where to get one that it
 * left out, and Chromium fetches it before it trusts any of them: anybody
 * who answers in place of the server could have this machine ask any
 * address in its own network, past the proxy of the request. So what
 * Chromium asks for by itself is sent to a proxy that does not exist,
 * and every request names the way it goes.
 */
static bool keep_to_requests(crnet_client_config *c)
{
	return crnet().client_config_set_proxy(c, "http://none.invalid") ==
			CRNET_OK &&
		crnet().client_config_set_proxy_bypass(c, "<-loopback>") ==
			CRNET_OK &&
		crnet().client_config_set_host_rules(c,
			"MAP none.invalid ~NOTFOUND") == CRNET_OK;
}

std::unique_ptr<http_client> make_crnet_http_client(void)
{
	/*
	 * Chromium is set up once per process and never taken down. A child
	 * has what it set up but none of its threads.
	 */
	static const pid_t first = getpid();

	if (getpid() != first || !crnet().complete)
		return nullptr;

	const handle<crnet_client_config> config(crnet().client_config_new());

	if (!config || !keep_to_requests(config.get()))
		return nullptr;
	crnet().client_config_set_cookies(config.get(), 0);
	/* A network interface that comes or goes is no reason to fail. */
	crnet().client_config_set_ignore_ip_address_changes(config.get(), 1);

	const signals_blocked blocked;
	handle<crnet_client> client(crnet().client_new(config.get()));

	if (!client)
		return nullptr;
	return std::make_unique<crnet_http_client>(std::move(client));
}

} /* namespace libsocial */
