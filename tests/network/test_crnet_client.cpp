// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * What is particular to the client made with crnet: what it sends, what
 * Chromium must not do by itself, proxies, threads and forks.
 */
#include <libsocial/http/crnet_client.hpp>

#include "http_server.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <dirent.h>
#include <dlfcn.h>
#include <fstream>
#include <sys/wait.h>

using namespace libsocial;
using namespace std::chrono_literals;

namespace {

struct collect : http_sink {
	error write(const char *data, std::size_t size) override
	{
		body.append(data, size);
		thread = std::this_thread::get_id();
		return error();
	}

	std::string	body;
	std::thread::id	thread;
};

/* The environment that names proxies, empty at the start of each test. */
class crnet_client_test : public testing::Test {
protected:
	void SetUp(void) override
	{
		for (const char *name : { "http_proxy", "https_proxy",
					  "all_proxy", "no_proxy", "HTTP_PROXY",
					  "HTTPS_PROXY", "ALL_PROXY",
					  "NO_PROXY" })
			unsetenv(name);
		ASSERT_NE(client, nullptr);
		/* So that nothing here waits for ever. */
		req.total_timeout = 10s;
	}

	void TearDown(void) override { SetUp(); }

	error get(const http_request &r)
	{
		sink.body.clear();
		return client->send(r, sink, &res);
	}

	/* What a server sees of a request with these headers. */
	std::string sent(const std::vector<http_header> &headers);

	std::unique_ptr<http_client>	client = make_crnet_http_client();
	http_request			req;
	http_response			res;
	collect				sink;
};

} /* namespace */

/* Hangs up, since the server has one connection at a time. */
static bool answer(int fd, const std::string &body = "ok")
{
	http_server::send_all(fd, "HTTP/1.1 200 OK\r\nConnection: close\r\n"
			      "Content-Length: " +
			      std::to_string(body.size()) + "\r\n\r\n" + body);
	return false;
}

std::string crnet_client_test::sent(const std::vector<http_header> &headers)
{
	std::string seen;
	http_server server([&](const std::string &r, int fd) {
		seen = r;
		return answer(fd);
	});

	req.url = server.url("/");
	req.headers = headers;

	const error e = get(req);

	EXPECT_FALSE(e) << e.message();
	/* The port differs from run to run. */
	return seen.substr(0, seen.find("Host:")) +
		seen.substr(seen.find("Connection:"));
}

/* What crnet's function of that name returns. It is loaded by then. */
static std::string own(const char *function)
{
	void *const file = dlopen(LIBSOCIAL_CRNET_SONAME,
				  RTLD_NOW | RTLD_NOLOAD);
	const auto f = reinterpret_cast<const char *(*)(void)>(
		file ? dlsym(file, function) : nullptr);

	return f ? f() : "";
}

/* " Chrome/155.0.0.0" of "... Chrome/155.0.0.0 Safari/537.36". */
static std::string own_version(void)
{
	const std::string own = ::own("crnet_default_user_agent");
	const std::size_t at = own.find(" Chrome/");

	return own.substr(at, own.find(' ', at + 1) - at);
}

TEST_F(crnet_client_test, adds_no_headers_of_a_browser)
{
	EXPECT_EQ(sent({}), "GET / HTTP/1.1\r\nConnection: keep-alive\r\n"
		  "Accept-Encoding: gzip, deflate, br, zstd\r\n\r\n");
	EXPECT_EQ(sent({{"X-B", "1"}, {"user-agent", "program/1.0"},
			{"X-A", ""}, {"Cookie", "a=1"}, {"X-B", "2"}}),
		  "GET / HTTP/1.1\r\nConnection: keep-alive\r\n"
		  "X-B: 1, 2\r\nuser-agent: program/1.0\r\nX-A: \r\n"
		  "Cookie: a=1\r\n"
		  "Accept-Encoding: gzip, deflate, br, zstd\r\n\r\n");
}

TEST_F(crnet_client_test, names_the_chrome_whose_handshake_it_makes)
{
	const std::string linux = "Mozilla/5.0 (X11; Linux x86_64) "
		"AppleWebKit/537.36 (KHTML, like Gecko)";
	const std::string windows = "Mozilla/5.0 (Windows NT 10.0; Win64; "
		"x64) AppleWebKit/537.36 (KHTML, like Gecko)";
	const std::string end = " Safari/537.36";

	EXPECT_EQ(linux + own_version() + end, own("crnet_default_user_agent"));
	for (const std::string &system : { linux, windows }) {
		const std::string r = sent({
			{"User-Agent", system + " Chrome/99.0.0.0" + end},
			{"sec-ch-ua", "\"Google Chrome\";v=\"99\""}});

		EXPECT_NE(r.find("\r\nUser-Agent: " + system + own_version() +
				 end + "\r\n"), std::string::npos) << r;
		EXPECT_NE(r.find(std::string("\r\nsec-ch-ua: ") +
				 own("crnet_default_sec_ch_ua") + "\r\n"),
			  std::string::npos) << r;
	}

	/* What does not say that it is Chrome stays as it is. */
	for (const std::string &other : {
		std::string("program/1.0 Chrome/99.0.0.0"),
		linux + " Chrome/99.0.0.0" + end + " Edg/99.0.0.0",
		std::string("Safari/537.36") })
		EXPECT_NE(sent({{"User-Agent", other}}).find(
				"\r\nUser-Agent: " + other + "\r\n"),
			  std::string::npos) << other;
}

TEST_F(crnet_client_test, refuses_a_header_that_would_be_two)
{
	req.url = "http://127.0.0.1:9/";
	req.headers = {{"X-A", "1\r\nX-B: 2"}};
	EXPECT_EQ(get(req).code(), errc::invalid_argument);
}

TEST_F(crnet_client_test, speaks_no_other_scheme)
{
	for (const char *url : { "ws://127.0.0.1/", "http", "http:/x", "",
				 "http://" }) {
		req.url = url;
		EXPECT_EQ(get(req).code(), errc::invalid_url) << url;
	}
}

TEST_F(crnet_client_test, gives_up_on_a_server_that_does_not_answer)
{
	http_server server([](const std::string &, int fd) {
		char c;

		return recv(fd, &c, 1, 0) > 0;
	});

	const auto start = std::chrono::steady_clock::now();

	/* No TLS handshake. */
	req.url = "https" + server.url("/").substr(4);
	req.connect_timeout = 200ms;
	EXPECT_EQ(get(req).code(), errc::timed_out);

	/* A connection, and nothing after it. */
	req.url = server.url("/");
	req.stall_timeout = 200ms;
	EXPECT_EQ(get(req).code(), errc::timed_out);
	/* Not the limit of the whole request. */
	EXPECT_LT(std::chrono::steady_clock::now() - start,
		  req.total_timeout);
}

TEST_F(crnet_client_test, leaves_redirects_to_the_caller)
{
	std::string location;
	http_server server([&](const std::string &, int fd) {
		http_server::send_all(fd, "HTTP/1.1 302 Found\r\nLocation: " +
				      location + "\r\nConnection: close\r\n"
				      "Content-Length: 0\r\n\r\n");
		return false;
	});

	req.url = server.url("/a");
	for (const char *to : { "/b", "//b.invalid/", "app://b", "file:///b",
				"b c" }) {
		const int before = server.connections();

		location = to;
		EXPECT_FALSE(get(req)) << to;
		EXPECT_EQ(res.status, 302) << to;
		ASSERT_NE(res.header("Location"), nullptr) << to;
		EXPECT_EQ(*res.header("Location"), to);
		EXPECT_EQ(server.connections(), before + 1) << to;
	}
}

TEST_F(crnet_client_test, calls_the_sink_on_the_thread_that_sends)
{
	http_server server([](const std::string &, int fd) {
		return answer(fd);
	});

	req.url = server.url("/");
	EXPECT_FALSE(get(req));
	EXPECT_EQ(sink.thread, std::this_thread::get_id());
}

/* A video larger than the memory must not be held in it. */
TEST_F(crnet_client_test, waits_for_a_slow_sink)
{
	static const std::size_t kSize = 64u << 20;
	std::atomic<std::size_t> passed_on{0};
	http_server server([&](const std::string &, int fd) {
		const std::string piece(1 << 20, 'x');

		http_server::send_all(fd, "HTTP/1.1 200 OK\r\n"
				      "Content-Length: " +
				      std::to_string(kSize) + "\r\n\r\n");
		for (std::size_t n = 0; n < kSize; n += piece.size()) {
			http_server::send_all(fd, piece);
			passed_on += piece.size();
		}
		return false;
	});
	struct slow : http_sink {
		error write(const char *, std::size_t n) override
		{
			if (size == 0) {
				/* Until the server has to wait too. */
				do {
					ahead = from;
					std::this_thread::sleep_for(200ms);
				} while (ahead != from);
			}
			size += n;
			return error();
		}

		explicit slow(std::atomic<std::size_t> &f) : from(f) {}

		std::atomic<std::size_t>	&from;
		std::size_t			ahead = 0;
		std::size_t			size = 0;
	} to(passed_on);

	req.url = server.url("/");
	EXPECT_FALSE(client->send(req, to, &res));
	EXPECT_EQ(to.size, kSize);
	/* What the sockets hold comes to it. */
	EXPECT_LT(to.ahead, kSize / 2);
}

/* ------------------------------------------------------------------ */
/* Proxies                                                             */
/* ------------------------------------------------------------------ */

TEST_F(crnet_client_test, takes_the_proxy_from_the_environment)
{
	std::string seen;
	http_server proxy([&](const std::string &r, int fd) {
		seen = r.substr(0, r.find('\r'));
		return answer(fd, "proxy");
	});
	http_server server([](const std::string &, int fd) {
		return answer(fd, "server");
	});
	const std::string to = proxy.url("");
	const struct {
		std::vector<std::pair<const char *, std::string>> env;
		const char *body;
	} kCases[] = {
		{ {{"http_proxy", to}}, "proxy" },
		{ {{"http_proxy", to + "/"}}, "proxy" },
		{ {{"http_proxy", to.substr(7)}}, "proxy" },
		{ {{"all_proxy", to}}, "proxy" },
		{ {{"ALL_PROXY", to}}, "proxy" },
		{ {{"http_proxy", ""}, {"all_proxy", to}}, "proxy" },
		{ {{"HTTP_PROXY", to}}, "server" },
		{ {{"https_proxy", to}}, "server" },
		{ {{"http_proxy", to}, {"no_proxy", "*"}}, "server" },
		{ {{"http_proxy", to}, {"no_proxy", "a, 127.0.0.1"}},
		  "server" },
		{ {{"http_proxy", to}, {"NO_PROXY", "127.0.0.0/8"}},
		  "server" },
		{ {{"http_proxy", to}, {"no_proxy", "127.0.0.4/29"}},
		  "server" },
		{ {{"http_proxy", to}, {"no_proxy", "127.0.0.4/30"}},
		  "proxy" },
		{ {{"http_proxy", to}, {"no_proxy", "0.0.1,7.0.0.1,::1"}},
		  "proxy" },
	};

	for (const auto &c : kCases) {
		std::string shown;

		for (const auto &v : c.env) {
			setenv(v.first, v.second.c_str(), 1);
			shown += std::string(v.first) + "=" + v.second + " ";
		}
		req.url = server.url("/x");

		const error e = get(req);

		EXPECT_FALSE(e) << shown << e.message();
		EXPECT_EQ(sink.body, c.body) << shown;
		for (const auto &v : c.env)
			unsetenv(v.first);
	}
	EXPECT_EQ(seen, "GET " + server.url("/x") + " HTTP/1.1");

	/* Names, which the proxy looks up. */
	setenv("http_proxy", to.c_str(), 1);
	setenv("no_proxy", ".b.invalid,c.invalid.", 1);
	for (const char *host : { "xb.invalid", "invalid", "c.invalid.x" }) {
		req.url = std::string("http://") + host + "/";
		EXPECT_FALSE(get(req)) << host;
	}
	for (const char *host : { "b.invalid", "A.B.invalid", "c.invalid",
				  "x.c.invalid." }) {
		req.url = std::string("http://") + host + "/";
		EXPECT_EQ(get(req).code(), errc::network_failed) << host;
	}
}

TEST_F(crnet_client_test, never_goes_around_the_proxy)
{
	http_server server([](const std::string &, int fd) {
		return answer(fd);
	});
	http_server refuses([](const std::string &, int fd) {
		http_server::send_all(fd, "HTTP/1.1 407 No\r\n"
				      "Proxy-Authenticate: Basic realm=x\r\n"
				      "Connection: close\r\n"
				      "Content-Length: 4\r\n\r\nauth");
		return false;
	});
	const std::string port = refuses.url("").substr(17);

	for (const std::string &proxy : {
		std::string("http://127.0.0.1:9"), std::string("http://"),
		std::string("ftp://127.0.0.1:") + port,
		std::string("socks4a://127.0.0.1:") + port,
		std::string("socks4://user@127.0.0.1:") + port,
		std::string("nonsense nonsense") }) {
		setenv("http_proxy", proxy.c_str(), 1);
		req.url = server.url("/");
		EXPECT_EQ(get(req).code(), errc::network_failed) << proxy;
	}
	EXPECT_EQ(refuses.connections(), 0);

	/* crnet would go to port 1080. */
	setenv("http_proxy", "socks5h://127.0.0.1:80", 1);
	EXPECT_NE(get(req).message().find("port 80"), std::string::npos);

	/* What a proxy says to CONNECT is no answer of the server's. */
	setenv("https_proxy", refuses.url("").c_str(), 1);
	req.url = "https" + server.url("/").substr(4);
	EXPECT_EQ(get(req).code(), errc::network_failed);
	EXPECT_EQ(sink.body, "");
	EXPECT_GT(refuses.connections(), 0);

	/* A greeting, and then the wait for its answer. */
	const int before = refuses.connections();

	setenv("http_proxy", ("socks5h://127.0.0.1:" + port).c_str(), 1);
	req.url = server.url("/");
	req.connect_timeout = 200ms;
	EXPECT_EQ(get(req).code(), errc::timed_out);
	EXPECT_GT(refuses.connections(), before);
	EXPECT_EQ(server.connections(), 0);
}

/* ------------------------------------------------------------------ */
/* What Chromium would do by itself                                    */
/* ------------------------------------------------------------------ */

/*
 * A certificate that names an address where its issuer's is to be had.
 * Nobody has signed it, so that anybody could have made it.
 */
TEST_F(crnet_client_test, asks_no_address_that_a_certificate_names)
{
	http_server named([](const std::string &, int fd) {
		return answer(fd);
	});
	http_server proxy([](const std::string &, int fd) {
		return answer(fd);
	});
	char dir[] = "/tmp/libsocial-test-XXXXXX";

	if (std::system("command -v openssl >/dev/null") != 0)
		GTEST_SKIP() << "no openssl program";
	ASSERT_NE(mkdtemp(dir), nullptr);

	const std::string in = std::string("cd ") + dir + " && ";

	ASSERT_EQ(std::system((in +
		"openssl req -x509 -newkey rsa:2048 -nodes -keyout ca.key "
		"-out ca -days 1 -subj /CN=ca 2>/dev/null && "
		"openssl req -newkey rsa:2048 -nodes -keyout key -out csr "
		"-subj /CN=localhost 2>/dev/null && "
		"echo 'subjectAltName=IP:127.0.0.1' >ext && "
		"echo 'authorityInfoAccess=caIssuers;URI:" +
		named.url("/ca") + "' >>ext && "
		"openssl x509 -req -in csr -CA ca -CAkey ca.key "
		"-set_serial 1 -days 1 -extfile ext -out cert 2>/dev/null")
		.c_str()), 0);

	/* It ends after as many connections, and in any case. */
	FILE *tls = popen((in + "exec timeout 20 openssl s_server -accept "
			   "127.0.0.1:0 -key key -cert cert -www -naccept 1 "
			   "2>/dev/null").c_str(), "r");
	char line[256] = "";
	int port = 0;

	ASSERT_NE(tls, nullptr);
	while (port == 0 && fgets(line, sizeof(line), tls))
		std::sscanf(line, "ACCEPT %*[^:]:%d", &port);
	EXPECT_NE(port, 0);

	setenv("http_proxy", proxy.url("").c_str(), 1);
	req.url = "https://127.0.0.1:" + std::to_string(port) + "/";

	const error e = get(req);

	EXPECT_EQ(e.code(), errc::tls_failed) << e.message();
	EXPECT_EQ(named.connections(), 0);
	EXPECT_EQ(proxy.connections(), 0);
	pclose(tls);
	EXPECT_EQ(std::system((in + "rm ca ca.key key csr ext cert && rmdir " +
			       dir).c_str()), 0);
}

/* ------------------------------------------------------------------ */
/* Threads and processes                                               */
/* ------------------------------------------------------------------ */

/* The signals that a thread of this process blocks. */
static unsigned long long blocked_by(const std::string &thread)
{
	std::ifstream in("/proc/self/task/" + thread + "/status");
	std::string word;

	while (in >> word) {
		if (word == "SigBlk:" && in >> word)
			return std::stoull(word, nullptr, 16);
	}
	return ~0ull;
}

TEST_F(crnet_client_test, leaves_signals_to_the_program)
{
	http_server server([](const std::string &, int fd) {
		return answer(fd);
	});
	const unsigned long long kTerm = 1ull << (SIGTERM - 1);
	int crnet = 0, others = 0;

	req.url = server.url("/");
	EXPECT_FALSE(get(req));

	DIR *dir = opendir("/proc/self/task");

	ASSERT_NE(dir, nullptr);
	while (const dirent *d = readdir(dir)) {
		if (d->d_name[0] == '.')
			continue;
		if (blocked_by(d->d_name) & kTerm)
			crnet++;
		else
			others++;
	}
	closedir(dir);
	/* This one and the server's, and with a sanitizer one of its own. */
	EXPECT_GE(crnet, 2);
	EXPECT_LE(others, 3);
}

/* The child has none of crnet's threads, and must not wait for them. */
TEST_F(crnet_client_test, says_that_it_does_not_work_after_a_fork)
{
	http_server server([](const std::string &, int fd) {
		return answer(fd);
	});

	req.url = server.url("/");
	EXPECT_FALSE(get(req));

	const pid_t pid = fork();

	if (pid == 0) {
		alarm(10);

		const bool ok = make_crnet_http_client() == nullptr &&
			get(req).code() == errc::internal;

		client.reset();
		_exit(ok ? 0 : 1);
	}
	ASSERT_GT(pid, 0);

	int status = -1;

	EXPECT_EQ(waitpid(pid, &status, 0), pid);
	EXPECT_EQ(status, 0);
	EXPECT_FALSE(get(req)) << "the parent goes on";
}
