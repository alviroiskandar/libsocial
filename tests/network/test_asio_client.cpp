// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * What the client made with Asio does by itself, where libcurl does it
 * for the other one: connections, names, TLS and proxies. What every
 * client has to do is in test_http_backends.cpp, and how answers are read
 * in test_asio_answer.cpp.
 */
#include <libsocial/http/asio_client.hpp>

#include "http_server.hpp"

#include <gtest/gtest.h>

#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <netdb.h>
#include <signal.h>

#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>

using namespace libsocial;
using namespace std::chrono_literals;

using steady = std::chrono::steady_clock;

/* What the names below "test" lead to: the resolver of these tests. */
static struct {
	std::mutex		lock;
	std::condition_variable	changed;
	std::vector<int>	ports;		/* of 127.0.0.1 */
	bool			hold = false;	/* "slow.test" waits */
	int			waiting = 0;
	bool			signals_blocked = false;
} names;

/*
 * Takes the place of the C library's in this program, and in the library,
 * which is linked into it.
 */
extern "C" int getaddrinfo(const char *host, const char *service,
			   const addrinfo *hints, addrinfo **out)
{
	using function = int (*)(const char *, const char *, const addrinfo *,
				 addrinfo **);
	static const function real = reinterpret_cast<function>(
		dlsym(RTLD_NEXT, "getaddrinfo"));
	const std::string name = host ? host : "";
	addrinfo **end = out;
	sigset_t now;

	if (name.size() < 5 || name.substr(name.size() - 5) != ".test")
		return real(host, service, hints, out);

	std::unique_lock<std::mutex> guard(names.lock);

	pthread_sigmask(SIG_SETMASK, nullptr, &now);
	names.signals_blocked = sigismember(&now, SIGTERM) == 1 &&
		sigismember(&now, SIGUSR1) == 1;
	if (name == "slow.test") {
		names.waiting++;
		names.changed.notify_all();
		names.changed.wait(guard, [] { return !names.hold; });
		names.waiting--;
		names.changed.notify_all();
		return EAI_AGAIN;
	}
	*out = nullptr;
	if (names.ports.empty())
		return real("127.0.0.1", service, hints, out);
	for (int port : names.ports) {
		const int rc = real("127.0.0.1", std::to_string(port).c_str(),
				    hints, end);

		if (rc != 0)
			return rc;
		while (*end)
			end = &(*end)->ai_next;
	}
	return 0;
}

static int port_of(const http_server &server)
{
	const std::string u = server.url("");

	return std::atoi(&u[u.rfind(':') + 1]);
}

static std::string answer(const std::string &body,
			  const std::string &headers = "")
{
	return "HTTP/1.1 200 OK\r\n" + headers + "Content-Length: " +
	       std::to_string(body.size()) + "\r\n\r\n" + body;
}

/* Whether it comes true within a time that is ample on a busy machine. */
static bool soon(const std::function<bool(void)> &f)
{
	for (int i = 0; i < 5000; i++) {
		if (f())
			return true;
		std::this_thread::sleep_for(1ms);
	}
	return false;
}

namespace {

struct collect : http_sink {
	error write(const char *data, std::size_t size) override
	{
		body.append(data, size);
		return error();
	}

	std::string	body;
};

/* A port that takes no more connections, but does not refuse them. */
class deaf_port {
public:
	deaf_port(void)
	{
		sockaddr_in at = {};
		socklen_t len = sizeof(at);

		at.sin_family = AF_INET;
		at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		for (int &fd : fds_)
			fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
		if (bind(fds_[0], reinterpret_cast<sockaddr *>(&at), len) ||
		    listen(fds_[0], 0) ||
		    getsockname(fds_[0], reinterpret_cast<sockaddr *>(&at),
				&len))
			throw std::runtime_error("cannot listen");
		port = ntohs(at.sin_port);
		/* These fill the queue of those that wait to be accepted. */
		for (int i = 1; i < 5; i++)
			(void)!connect(fds_[i],
				       reinterpret_cast<sockaddr *>(&at), len);
		std::this_thread::sleep_for(20ms);
	}

	~deaf_port(void)
	{
		for (int fd : fds_)
			close(fd);
	}

	int	port = 0;

private:
	int	fds_[5];
};

class asio_test : public testing::Test {
protected:
	void SetUp(void) override
	{
		for (const char *name : { "http_proxy", "HTTPS_PROXY",
					  "https_proxy", "ALL_PROXY",
					  "all_proxy", "NO_PROXY",
					  "no_proxy" })
			unsetenv(name);
		ASSERT_NE(client, nullptr);
		req.total_timeout = 10s;
	}

	/*
	 * Another client, which has none of the connections of the one
	 * before. The servers here take one connection at a time.
	 */
	void start_again(void)
	{
		client = make_asio_http_client();
		ASSERT_NE(client, nullptr);
	}

	void TearDown(void) override
	{
		const std::lock_guard<std::mutex> guard(names.lock);

		names.ports.clear();
	}

	error get(const std::string &address)
	{
		req.url = address;
		sink.body.clear();
		return client->send(req, sink, &res);
	}

	std::unique_ptr<http_client>	client = make_asio_http_client();
	http_request			req;
	http_response			res;
	collect				sink;
};

} /* namespace */

TEST_F(asio_test, sends_what_http_needs_and_no_more)
{
	std::string seen;
	http_server server([&](const std::string &r, int fd) {
		seen = r;
		http_server::send_all(fd, answer("x"));
		return true;
	});
	const std::string host = server.url("").substr(7);

	req.headers = {{"User-Agent", "test"}, {"X-Empty", ""}};
	EXPECT_FALSE(get(server.url("/a/../b?c=d%20e#f")));
	EXPECT_EQ(seen, "GET /b?c=d%20e HTTP/1.1\r\nHost: " + host + "\r\n"
		  "User-Agent: test\r\nX-Empty:\r\n"
		  "Accept-Encoding: gzip, deflate\r\n\r\n");

	/* What the caller sets is not sent twice. */
	req.headers = {{"host", "other.example"}, {"accept-encoding", "gzip"}};
	EXPECT_FALSE(get(server.url("")));
	EXPECT_EQ(seen, "GET / HTTP/1.1\r\nhost: other.example\r\n"
		  "accept-encoding: gzip\r\n\r\n");

	req.headers.clear();
	req.method = http_method::post;
	EXPECT_FALSE(get(server.url("/")));
	EXPECT_EQ(seen, "POST / HTTP/1.1\r\nHost: " + host + "\r\n"
		  "Accept-Encoding: gzip, deflate\r\nContent-Length: 0\r\n"
		  "\r\n");
}

TEST_F(asio_test, refuses_headers_that_would_change_the_request)
{
	http_server server([](const std::string &, int fd) {
		http_server::send_all(fd, answer("x"));
		return true;
	});
	const http_header kBad[] = {
		{ "X", "a\r\nY: b" }, { "X", "a\nY: b" }, { "X", "a\rb" },
		{ "X", std::string("a\0b", 3) }, { "X: a\r\nY", "b" },
		{ "", "a" }, { "X ", "a" }, { "X:", "a" },
		{ "Content-Length", "5" }, { "transfer-encoding", "chunked" },
	};

	for (const http_header &h : kBad) {
		req.headers = { h };
		EXPECT_EQ(get(server.url("/")).code(), errc::invalid_argument)
			<< h.name;
	}
	EXPECT_EQ(server.connections(), 0);
}

TEST_F(asio_test, refuses_what_is_no_address)
{
	for (const char *address : { "", "nonsense", "ftp://127.0.0.1/",
				     "http://", "http://a b/",
				     "http://user@127.0.0.1/",
				     "http://127.0.0.1:0/",
				     "http://127.0.0.1/a b",
				     "http://127.0.0.1/\r\nX: y" })
		EXPECT_EQ(get(address).code(), errc::invalid_url) << address;
}

TEST_F(asio_test, replaces_a_connection_that_was_closed)
{
	int requests = 0;
	http_server server([&](const std::string &, int fd) {
		requests++;
		/* The fourth finds the connection open, but gets nothing. */
		if (requests == 4)
			return false;
		http_server::send_all(fd, answer(std::to_string(requests)));
		return requests != 1;
	});

	EXPECT_FALSE(get(server.url("/")));
	EXPECT_EQ(sink.body, "1");
	std::this_thread::sleep_for(20ms);
	EXPECT_FALSE(get(server.url("/")));
	EXPECT_EQ(sink.body, "2");
	EXPECT_EQ(server.connections(), 2);
	EXPECT_FALSE(get(server.url("/")));
	EXPECT_EQ(sink.body, "3");
	EXPECT_EQ(server.connections(), 2);

	const error e = get(server.url("/"));

	EXPECT_FALSE(e) << e.message();
	EXPECT_EQ(sink.body, "5");
	EXPECT_EQ(server.connections(), 3);
}

TEST_F(asio_test, sends_nothing_twice_that_may_have_been_heard)
{
	int requests = 0;
	const char *last = "";
	http_server server([&](const std::string &, int fd) {
		requests++;
		if (requests % 2 == 1) {
			http_server::send_all(fd, answer("x"));
			return true;
		}
		http_server::send_all(fd, last);
		return false;
	});

	/* A POST may have done something. */
	req.method = http_method::post;
	EXPECT_FALSE(get(server.url("/")));
	EXPECT_EQ(get(server.url("/")).code(), errc::network_failed);
	EXPECT_EQ(requests, 2);

	/* This one was answered, if badly. */
	req.method = http_method::get;
	last = "H";
	EXPECT_FALSE(get(server.url("/")));
	EXPECT_EQ(get(server.url("/")).code(), errc::network_failed);
	EXPECT_EQ(requests, 4);

	/* And this one was the first on its connection. */
	last = "";
	requests = 1;
	EXPECT_EQ(get(server.url("/")).code(), errc::network_failed);
	EXPECT_EQ(requests, 2);
	EXPECT_EQ(server.connections(), 3);
}

TEST_F(asio_test, does_not_use_a_connection_with_something_left)
{
	bool late = false;
	int requests = 0;
	std::atomic<int> done{0};
	const std::string more = answer("the answer to something else");
	http_server server([&](const std::string &, int fd) {
		const std::string right = answer(std::to_string(++requests));

		http_server::send_all(fd, late ? right : right + more);
		if (late) {
			std::this_thread::sleep_for(20ms);
			http_server::send_all(fd, more);
		}
		done++;
		return true;
	});

	for (int i = 1; i <= 4; i++) {
		late = i > 2;
		EXPECT_FALSE(get(server.url("/")));
		EXPECT_EQ(sink.body, std::to_string(i));
		EXPECT_TRUE(soon([&] { return done == i; }));
	}
	EXPECT_EQ(server.connections(), 4);
}

TEST_F(asio_test, keeps_connections_to_several_servers)
{
	const http_server::handler h = [](const std::string &, int fd) {
		http_server::send_all(fd, answer("x"));
		return true;
	};
	http_server a(h);
	http_server b(h);

	for (int i = 0; i < 3; i++) {
		EXPECT_FALSE(get(a.url("/")));
		EXPECT_FALSE(get(b.url("/")));
	}
	EXPECT_EQ(a.connections(), 1);
	EXPECT_EQ(b.connections(), 1);
}

TEST_F(asio_test, works_after_a_broken_answer)
{
	static const char *const kBroken[] = {
		"HTTP/1.1 200 OK\r\nContent-Length: 1\r\n"
		"Transfer-Encoding: chunked\r\n\r\n1\r\nx\r\n0\r\n\r\n",
		"HTTP/1.1 200 OK\r\nContent-Length: 1\r\n"
		"Content-Length: 2\r\n\r\nxy",
		"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
		"x\r\n",
		"SSH-2.0-OpenSSH_9.6\r\n",
	};
	std::string next;
	http_server server([&](const std::string &, int fd) {
		http_server::send_all(fd, next);
		return true;
	});

	for (const char *broken : kBroken) {
		next = broken;
		EXPECT_EQ(get(server.url("/")).code(), errc::network_failed)
			<< broken;
		next = answer("good");
		EXPECT_FALSE(get(server.url("/")));
		EXPECT_EQ(sink.body, "good");
	}
}

TEST_F(asio_test, a_reset_is_no_end)
{
	http_server server([](const std::string &, int fd) {
		const linger now = { 1, 0 };

		http_server::send_all(fd, "HTTP/1.1 200 OK\r\n\r\nhalf");
		std::this_thread::sleep_for(20ms);
		setsockopt(fd, SOL_SOCKET, SO_LINGER, &now, sizeof(now));
		return false;
	});

	EXPECT_EQ(get(server.url("/")).code(), errc::network_failed);
}

/* The program's handler for SIGPIPE is the default one, which ends it. */
TEST_F(asio_test, a_server_that_hangs_up_raises_no_signal)
{
	const char *said = "";
	http_server server([&](const std::string &, int fd) {
		http_server::send_all(fd, said);
		return false;
	});

	signal(SIGPIPE, SIG_DFL);
	req.method = http_method::post;
	req.body.assign(16u << 20, 'x');
	EXPECT_EQ(get(server.url("/")).code(), errc::network_failed);

	/* It does not want all of that, and says so. */
	said = "HTTP/1.1 413 Too Large\r\nContent-Length: 3\r\n\r\nno!";

	const error e = get(server.url("/"));

	EXPECT_FALSE(e) << e.message();
	EXPECT_EQ(res.status, 413);
	EXPECT_EQ(sink.body, "no!");
}

TEST_F(asio_test, its_sockets_are_closed_in_other_programs)
{
	http_server server([](const std::string &, int fd) {
		http_server::send_all(fd, answer("x"));
		return true;
	});
	int found = 0;

	EXPECT_FALSE(get(server.url("/")));

	/* The connection stays open for the next request. */
	for (int fd = 0; fd < 1024; fd++) {
		sockaddr_in peer = {};
		socklen_t len = sizeof(peer);

		if (getpeername(fd, reinterpret_cast<sockaddr *>(&peer),
				&len) != 0 || ntohs(peer.sin_port) !=
		    port_of(server))
			continue;
		found++;
		EXPECT_NE(fcntl(fd, F_GETFD) & FD_CLOEXEC, 0);
	}
	EXPECT_EQ(found, 1);
}

TEST_F(asio_test, gives_up_on_a_server_that_does_not_answer)
{
	const deaf_port deaf;
	const steady::time_point start = steady::now();

	req.connect_timeout = 200ms;
	EXPECT_EQ(get("http://127.0.0.1:" + std::to_string(deaf.port) + "/")
		  .code(), errc::timed_out);
	EXPECT_GE(steady::now() - start, 200ms);
	EXPECT_LT(steady::now() - start, 2s);

	/* The time for everything counts here as well. */
	req.connect_timeout = 0ms;
	req.total_timeout = 100ms;
	EXPECT_EQ(get("http://127.0.0.1:" + std::to_string(deaf.port) + "/")
		  .code(), errc::timed_out);
	EXPECT_LT(steady::now() - start, 3s);
}

TEST_F(asio_test, tries_the_other_addresses)
{
	http_server server([](const std::string &, int fd) {
		http_server::send_all(fd, answer("x"));
		return false;
	});
	const deaf_port deaf;
	int refused;

	{
		http_server gone([](const std::string &, int) {
			return false;
		});

		refused = port_of(gone);
	}

	req.connect_timeout = 10s;
	names.ports.assign(5, refused);
	names.ports.push_back(port_of(server));

	const steady::time_point start = steady::now();

	EXPECT_FALSE(get("http://several.test/"));
	EXPECT_LT(steady::now() - start, 1s) << "a refusal is no reason to "
						"wait";

	/* It does not wait until the first has used up all the time. */
	names.ports = { deaf.port, port_of(server) };
	EXPECT_FALSE(get("http://several.test/"));
	EXPECT_LT(steady::now() - start, 5s);

	names.ports = { refused, refused };
	EXPECT_EQ(get("http://several.test/").code(), errc::network_failed);
}

TEST_F(asio_test, says_that_a_name_leads_nowhere)
{
	const error e = get("http://nowhere.invalid/");

	EXPECT_EQ(e.code(), errc::network_failed);
	EXPECT_NE(e.message().find("nowhere.invalid"), std::string::npos);
}

TEST_F(asio_test, gives_up_on_a_name_that_takes_too_long)
{
	const steady::time_point start = steady::now();

	names.hold = true;
	req.connect_timeout = 200ms;
	EXPECT_EQ(get("http://slow.test/").code(), errc::timed_out);
	EXPECT_GE(steady::now() - start, 200ms);
	EXPECT_LT(steady::now() - start, 2s);

	/* Neither the next request nor the end of the client waits for it. */
	http_server server([](const std::string &, int fd) {
		http_server::send_all(fd, answer("x"));
		return true;
	});

	EXPECT_FALSE(get(server.url("/")));
	client.reset();
	EXPECT_LT(steady::now() - start, 3s);

	std::unique_lock<std::mutex> guard(names.lock);

	EXPECT_EQ(names.waiting, 1);
	EXPECT_TRUE(names.signals_blocked) << "a handler of the program's "
					      "could run on the thread";
	names.hold = false;
	names.changed.notify_all();
	EXPECT_TRUE(names.changed.wait_for(guard, 5s, [] {
		return names.waiting == 0;
	}));
}

static int threads(void)
{
	DIR *dir = opendir("/proc/self/task");
	int n = 0;

	while (dir && readdir(dir))
		n++;
	if (dir)
		closedir(dir);
	return n;
}

TEST_F(asio_test, leaves_no_thread_behind)
{
	http_server server([](const std::string &, int fd) {
		http_server::send_all(fd, answer("x"));
		return true;
	});
	const int before = threads();

	names.ports = { port_of(server) };
	EXPECT_FALSE(get("http://a.test/"));
	/* Fewer when one of the test before had not ended yet. */
	EXPECT_TRUE(soon([&] { return threads() <= before; }));
}

TEST_F(asio_test, asks_a_proxy_for_http)
{
	std::string seen;
	http_server proxy([&](const std::string &r, int fd) {
		seen = r;
		http_server::send_all(fd, answer("from the proxy"));
		return false;
	});
	http_server server([](const std::string &, int fd) {
		http_server::send_all(fd, answer("from the server"));
		return true;
	});

	setenv("http_proxy", ("http://us%65r:pass@127.0.0.1:" +
			      std::to_string(port_of(proxy))).c_str(), 1);
	EXPECT_FALSE(get("http://a.example:81/b?c"));
	EXPECT_EQ(sink.body, "from the proxy");
	EXPECT_EQ(seen, "GET http://a.example:81/b?c HTTP/1.1\r\n"
		  "Host: a.example:81\r\n"
		  "Accept-Encoding: gzip, deflate\r\n"
		  "Proxy-Authorization: Basic dXNlcjpwYXNz\r\n\r\n");

	setenv("no_proxy", "127.0.0.1", 1);
	EXPECT_FALSE(get(server.url("/")));
	EXPECT_EQ(sink.body, "from the server");

	/* The connection that is still open to the server is not used. */
	unsetenv("no_proxy");
	EXPECT_FALSE(get(server.url("/")));
	EXPECT_EQ(sink.body, "from the proxy");
}

TEST_F(asio_test, does_not_go_around_a_proxy)
{
	http_server server([](const std::string &, int fd) {
		http_server::send_all(fd, answer("x"));
		return true;
	});

	for (const char *proxy : { "socks5h://127.0.0.1:1", "https://h:1",
				   "http://a b" }) {
		setenv("http_proxy", proxy, 1);
		EXPECT_EQ(get(server.url("/")).code(), errc::network_failed)
			<< proxy;
	}
	EXPECT_EQ(server.connections(), 0);
}

TEST_F(asio_test, a_proxy_may_refuse)
{
	std::string seen;
	std::string said = "HTTP/1.1 407 Proxy Authentication Required\r\n"
		"Content-Length: 5\r\n\r\nlogin";
	http_server proxy([&](const std::string &r, int fd) {
		seen = r;
		http_server::send_all(fd, said);
		return true;
	});

	setenv("https_proxy", proxy.url("").c_str(), 1);
	req.headers = {{"User-Agent", "for the server only"}};

	const error e = get("https://a.example/secret");

	EXPECT_EQ(e.code(), errc::network_failed);
	EXPECT_NE(e.message().find("407"), std::string::npos) << e.message();
	EXPECT_EQ(sink.body, "");
	EXPECT_EQ(seen, "CONNECT a.example:443 HTTP/1.1\r\n"
		  "Host: a.example:443\r\n\r\n");

	/* The server has not been asked for anything yet. */
	said = "HTTP/1.1 200 OK\r\n\r\n" + answer("x");
	EXPECT_EQ(get("https://a.example/").code(), errc::network_failed);
	EXPECT_EQ(sink.body, "");
}

namespace {

struct ssl_deleter {
	void operator()(SSL_CTX *c) const { SSL_CTX_free(c); }
	void operator()(X509 *c) const { X509_free(c); }
	void operator()(EVP_PKEY *k) const { EVP_PKEY_free(k); }
};

/* A server for https on the loopback interface. */
class tls_server {
public:
	/* Gets a request and answers it; false hangs up. */
	using handler = std::function<bool(const std::string &req, SSL *s)>;

	/* The names are as in "DNS:a.test,IP:127.0.0.1"; "" for none. */
	tls_server(const std::string &alt_names, handler h):
		handler_(std::move(h)),
		key_(EVP_PKEY_Q_keygen(nullptr, nullptr, "EC", "P-256")),
		cert_(X509_new()),
		context_(SSL_CTX_new(TLS_server_method()))
	{
		X509 *c = cert_.get();
		X509_NAME *subject = X509_get_subject_name(c);

		X509_set_version(c, X509_VERSION_3);
		ASN1_INTEGER_set(X509_get_serialNumber(c), 1);
		X509_gmtime_adj(X509_getm_notBefore(c), -3600);
		X509_gmtime_adj(X509_getm_notAfter(c), 3600);
		X509_NAME_add_entry_by_txt(
			subject, "CN", MBSTRING_ASC,
			reinterpret_cast<const unsigned char *>("a.test"), -1,
			-1, 0);
		X509_set_issuer_name(c, subject);
		X509_set_pubkey(c, key_.get());
		if (!alt_names.empty()) {
			X509_EXTENSION *e = X509V3_EXT_conf_nid(
				nullptr, nullptr, NID_subject_alt_name,
				alt_names.c_str());

			X509_add_ext(c, e, -1);
			X509_EXTENSION_free(e);
		}
		X509_sign(c, key_.get(), EVP_sha256());
		SSL_CTX_use_certificate(context_.get(), c);
		SSL_CTX_use_PrivateKey(context_.get(), key_.get());
		SSL_CTX_set_tlsext_servername_callback(context_.get(), on_name);
		SSL_CTX_set_tlsext_servername_arg(context_.get(), this);
		SSL_CTX_set_alpn_select_cb(context_.get(), on_alpn, this);
	}

	SSL_CTX *context(void) { return context_.get(); }

	/* Makes the clients that are made from now on trust it. */
	void trust(void)
	{
		char path[] = "/tmp/libsocial-test-XXXXXX";
		const int fd = mkstemp(path);
		FILE *f = fdopen(fd, "w");

		PEM_write_X509(f, cert_.get());
		fclose(f);
		setenv("SSL_CERT_FILE", path, 1);
		path_ = path;
	}

	~tls_server(void)
	{
		if (!path_.empty()) {
			unlink(path_.c_str());
			unsetenv("SSL_CERT_FILE");
		}
	}

	/* What a connection is served by, from its first byte on. */
	void serve(int fd)
	{
		SSL *s = SSL_new(context_.get());
		sigset_t pipe;

		/* OpenSSL's socket raises it. */
		sigemptyset(&pipe);
		sigaddset(&pipe, SIGPIPE);
		pthread_sigmask(SIG_BLOCK, &pipe, nullptr);
		SSL_set_fd(s, fd);
		if (SSL_accept(s) == 1) {
			std::string r;
			char c;

			handshakes++;
			while (SSL_read(s, &c, 1) == 1) {
				r += c;
				if (r.size() < 4 ||
				    r.compare(r.size() - 4, 4, "\r\n\r\n"))
					continue;
				if (!handler_(r, s))
					break;
				r.clear();
			}
		}
		ERR_clear_error();
		SSL_free(s);
	}

	static void send(SSL *s, const std::string &data)
	{
		SSL_write(s, data.data(), static_cast<int>(data.size()));
	}

	std::atomic<int>	handshakes{0};
	/* What the client asked for. */
	std::string		name;
	std::string		protocols;

private:
	static int on_name(SSL *s, int *, void *arg)
	{
		const char *n = SSL_get_servername(s,
						   TLSEXT_NAMETYPE_host_name);

		static_cast<tls_server *>(arg)->name = n ? n : "";
		return SSL_TLSEXT_ERR_OK;
	}

	static int on_alpn(SSL *, const unsigned char **, unsigned char *,
			   const unsigned char *in, unsigned int size,
			   void *arg)
	{
		static_cast<tls_server *>(arg)->protocols.assign(
			reinterpret_cast<const char *>(in), size);
		return SSL_TLSEXT_ERR_NOACK;
	}

	handler					handler_;
	std::unique_ptr<EVP_PKEY, ssl_deleter>	key_;
	std::unique_ptr<X509, ssl_deleter>	cert_;
	std::unique_ptr<SSL_CTX, ssl_deleter>	context_;
	std::string				path_;
};

/* Accepts connections for it, one at a time. */
class tls_port {
public:
	explicit tls_port(tls_server &server)
	{
		sockaddr_in at = {};
		socklen_t len = sizeof(at);

		at.sin_family = AF_INET;
		at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		listen_ = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
		if (listen_ < 0 ||
		    bind(listen_, reinterpret_cast<sockaddr *>(&at), len) ||
		    listen(listen_, 8) ||
		    getsockname(listen_, reinterpret_cast<sockaddr *>(&at),
				&len))
			throw std::runtime_error("cannot listen");
		port = ntohs(at.sin_port);
		thread_ = std::thread([this, &server] {
			int fd;

			while ((fd = accept(listen_, nullptr, nullptr)) >= 0) {
				client_ = fd;
				if (!stop_)
					server.serve(fd);
				client_ = -1;
				close(fd);
			}
		});
	}

	~tls_port(void)
	{
		stop_ = true;
		shutdown(listen_, SHUT_RDWR);
		if (client_ >= 0)
			shutdown(client_, SHUT_RDWR);
		thread_.join();
		close(listen_);
	}

	std::string url(const std::string &host) const
	{
		return "https://" + host + ":" + std::to_string(port) + "/";
	}

	int	port = 0;

private:
	int			listen_ = -1;
	std::atomic<int>	client_{-1};
	std::atomic<bool>	stop_{false};
	std::thread		thread_;
};

} /* namespace */

static bool say_hello(const std::string &, SSL *s)
{
	tls_server::send(s, answer("hello"));
	return true;
}

TEST_F(asio_test, speaks_tls_to_the_right_server)
{
	tls_server server("DNS:a.test,DNS:*.b.test,IP:127.0.0.1", say_hello);
	const tls_port port(server);

	/* Nobody vouches for it yet. */
	error e = get(port.url("a.test"));

	EXPECT_EQ(e.code(), errc::tls_failed) << e.message();
	EXPECT_NE(e.message().find("certificate"), std::string::npos)
		<< e.message();

	server.trust();
	start_again();
	e = get(port.url("a.test"));
	EXPECT_FALSE(e) << e.message();
	EXPECT_EQ(sink.body, "hello");
	EXPECT_EQ(server.name, "a.test");
	EXPECT_EQ(server.protocols, "\x08http/1.1");

	/* The tickets that the server sends do not cost the connection. */
	EXPECT_FALSE(get(port.url("a.test")));
	EXPECT_EQ(server.handshakes, 1);

	start_again();
	e = get(port.url("x.b.test"));
	EXPECT_FALSE(e) << e.message();
	EXPECT_EQ(server.name, "x.b.test");
	start_again();
	e = get(port.url("127.0.0.1"));
	EXPECT_FALSE(e) << e.message();
	EXPECT_EQ(server.name, "") << "an address is no name";
	start_again();

	for (const char *other : { "b.test", "x.y.b.test", "c.test",
				   "aa.test" }) {
		e = get(port.url(other));
		EXPECT_EQ(e.code(), errc::tls_failed) << other;
		EXPECT_EQ(sink.body, "");
	}
}

TEST_F(asio_test, a_name_that_is_not_meant_for_it_does_not_count)
{
	/* The subject says "a.test", which nobody checks when it is signed. */
	tls_server server("DNS:other.test", say_hello);
	tls_server nameless("", say_hello);

	for (tls_server *s : { &server, &nameless }) {
		const tls_port port(*s);

		s->trust();
		start_again();
		EXPECT_EQ(get(port.url("a.test")).code(), errc::tls_failed);
		EXPECT_EQ(get(port.url("127.0.0.1")).code(), errc::tls_failed);
	}
}

TEST_F(asio_test, refuses_old_versions_of_tls)
{
	tls_server server("DNS:a.test", say_hello);
	const tls_port port(server);

	server.trust();
	start_again();
	SSL_CTX_set_security_level(server.context(), 0);
	SSL_CTX_set_max_proto_version(server.context(), TLS1_1_VERSION);
	EXPECT_EQ(get(port.url("a.test")).code(), errc::tls_failed);
	SSL_CTX_set_max_proto_version(server.context(), TLS1_2_VERSION);

	const error e = get(port.url("a.test"));

	EXPECT_FALSE(e) << e.message();
}

TEST_F(asio_test, the_time_to_connect_is_for_tls_as_well)
{
	/* It waits for the end of a request that never comes. */
	http_server server([](const std::string &, int) { return false; });

	req.connect_timeout = 200ms;
	EXPECT_EQ(get("https" + server.url("/").substr(4)).code(),
		  errc::timed_out);
}

TEST_F(asio_test, tls_says_where_a_body_ends)
{
	bool polite = false;
	std::string said;
	tls_server server("DNS:a.test", [&](const std::string &, SSL *s) {
		tls_server::send(s, said);
		if (polite)
			SSL_shutdown(s);
		return false;
	});
	const tls_port port(server);

	server.trust();
	start_again();

	/* Anybody on the way can close a connection. */
	said = "HTTP/1.1 200 OK\r\n\r\nhalf?";
	EXPECT_EQ(get(port.url("a.test")).code(), errc::network_failed);
	polite = true;

	const error e = get(port.url("a.test"));

	EXPECT_FALSE(e) << e.message();
	EXPECT_EQ(sink.body, "half?");

	/* A length says it as well. */
	polite = false;
	said = answer("whole");
	EXPECT_FALSE(get(port.url("a.test")));
	EXPECT_EQ(sink.body, "whole");
	EXPECT_FALSE(get(port.url("a.test"))) << "on another connection";
	said = "HTTP/1.1 200 OK\r\nContent-Length: 9\r\n\r\nhalf";
	EXPECT_EQ(get(port.url("a.test")).code(), errc::network_failed);
}

TEST_F(asio_test, tls_hides_nothing_that_is_left_over)
{
	int requests = 0;
	std::atomic<int> done{0};
	tls_server server("DNS:a.test", [&](const std::string &, SSL *s) {
		/* Two records, which may well arrive as one packet. */
		tls_server::send(s, answer(std::to_string(++requests)));
		tls_server::send(s, answer("for somebody else"));
		done++;
		return true;
	});
	const tls_port port(server);

	server.trust();
	start_again();
	for (int i = 1; i <= 3; i++) {
		EXPECT_FALSE(get(port.url("a.test")));
		EXPECT_EQ(sink.body, std::to_string(i));
		EXPECT_TRUE(soon([&] { return done == i; }));
	}
	EXPECT_EQ(server.handshakes, 3);
}

/* OpenSSL has taken those bytes in, but has nothing to say about them. */
TEST_F(asio_test, tls_hides_no_half_of_a_record)
{
	std::atomic<int> done{0};
	tls_server server("DNS:a.test", [&](const std::string &r, SSL *s) {
		say_hello(r, s);
		http_server::send_all(SSL_get_fd(s), "\x17\x03\x03");
		done++;
		return true;
	});
	const tls_port port(server);

	server.trust();
	start_again();
	for (int i = 1; i <= 3; i++) {
		EXPECT_FALSE(get(port.url("a.test")));
		EXPECT_EQ(sink.body, "hello");
		EXPECT_EQ(server.handshakes, i);
		EXPECT_TRUE(soon([&] { return done == i; }));
	}
}

TEST_F(asio_test, tls_carries_large_bodies)
{
	std::string large;
	std::string seen;
	tls_server server("DNS:a.test", [&](const std::string &r, SSL *s) {
		seen = r;
		seen.resize(r.size() + large.size());

		std::size_t at = r.size();

		while (at < seen.size()) {
			const int n = SSL_read(
				s, &seen[at],
				static_cast<int>(seen.size() - at));

			if (n <= 0)
				return false;
			at += static_cast<std::size_t>(n);
		}
		tls_server::send(s, answer(large));
		return true;
	});
	const tls_port port(server);

	for (int i = 0; large.size() < 5u << 20; i++)
		large += std::to_string(i);
	server.trust();
	start_again();
	req.method = http_method::post;
	req.body = large;

	const error e = get(port.url("a.test"));

	EXPECT_FALSE(e) << e.message();
	EXPECT_TRUE(sink.body == large);
	EXPECT_TRUE(seen.substr(seen.size() - large.size()) == large);
}

/*
 * The time without a byte is over when a byte comes, not when all of a
 * record has.
 */
TEST_F(asio_test, a_slow_record_does_not_stand_still)
{
	tls_server server("DNS:a.test", [](const std::string &, SSL *s) {
		const int fd = SSL_get_fd(s);
		BIO *memory = BIO_new(BIO_s_mem());
		char record[4096];

		SSL_set0_wbio(s, memory);
		tls_server::send(s, answer(std::string(1000, 'x')));

		const int size = BIO_read(memory, record, sizeof(record));

		for (int at = 0; at < size; at += 120) {
			const int n = std::min(120, size - at);

			http_server::send_all(fd, std::string(
				&record[at], static_cast<std::size_t>(n)));
			std::this_thread::sleep_for(150ms);
		}
		return false;
	});
	const tls_port port(server);

	server.trust();
	start_again();
	req.stall_timeout = 1s;

	const error e = get(port.url("a.test"));

	EXPECT_FALSE(e) << e.message();
	EXPECT_EQ(sink.body.size(), 1000u);
}

TEST_F(asio_test, goes_through_a_proxy_unread)
{
	std::string seen;
	tls_server server("DNS:a.test", [&](const std::string &r, SSL *s) {
		seen = r;
		return say_hello(r, s);
	});
	std::string asked;
	http_server proxy([&](const std::string &r, int fd) {
		asked = r;
		/* Such an answer has no body, whatever it says. */
		http_server::send_all(fd, "HTTP/1.1 200 Connected\r\n"
				      "Content-Length: 5\r\n"
				      "Transfer-Encoding: chunked\r\n\r\n");
		server.serve(fd);
		return false;
	});

	server.trust();
	start_again();
	setenv("HTTPS_PROXY", ("u:p@127.0.0.1:" +
			       std::to_string(port_of(proxy))).c_str(), 1);
	req.headers = {{"X-Mine", "1"}};

	/* The proxy looks up the name, so this program does not have to. */
	const error e = get("https://a.test/path");

	EXPECT_FALSE(e) << e.message();
	EXPECT_EQ(sink.body, "hello");
	EXPECT_EQ(asked, "CONNECT a.test:443 HTTP/1.1\r\nHost: a.test:443\r\n"
		  "Proxy-Authorization: Basic dTpw\r\n\r\n");
	EXPECT_EQ(server.name, "a.test");
	EXPECT_NE(seen.find("GET /path HTTP/1.1\r\n"), std::string::npos);
	EXPECT_NE(seen.find("X-Mine: 1\r\n"), std::string::npos);
	EXPECT_EQ(seen.find("Proxy-"), std::string::npos);

	EXPECT_FALSE(get("https://a.test/again"));
	EXPECT_EQ(proxy.connections(), 1);

	/* The certificate has to be the server's, not the proxy's. */
	start_again();
	EXPECT_EQ(get("https://c.test/").code(), errc::tls_failed);
}
