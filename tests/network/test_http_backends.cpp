// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * What http_client promises, asked of every client that the library was
 * built with.
 */
#include <libsocial/http.hpp>

#include "http_server.hpp"

#include <gtest/gtest.h>

#include <csignal>
#include <cstdlib>
#include <sys/wait.h>

using namespace libsocial;
using namespace std::chrono_literals;

namespace {

struct collect : http_sink {
	error write(const char *data, std::size_t size) override
	{
		if (res && !seen_status)
			seen_status = res->status;
		if (throws)
			throw std::runtime_error("from the sink");
		if (refuse)
			return error(errc::too_large, "enough");
		body.append(data, size);
		return error();
	}

	std::string		body;
	const http_response	*res = nullptr;
	int			seen_status = 0;
	bool			refuse = false;
	bool			throws = false;
};

class backend_test : public testing::TestWithParam<http_backend> {
protected:
	void SetUp(void) override { ASSERT_NE(client, nullptr); }

	error get(const http_request &r)
	{
		sink.res = &res;
		sink.body.clear();
		return client->send(r, sink, &res);
	}

	std::unique_ptr<http_client>	client = make_http_client(GetParam());
	http_request			req;
	http_response			res;
	collect				sink;
};

} /* namespace */

static const struct {
	http_backend	backend;
	const char	*name;
} kNames[] = {
	{ http_backend::curl, "curl" },
	{ http_backend::asio, "asio" },
	{ http_backend::crnet, "crnet" },
};

static std::vector<http_backend> built(void)
{
	std::vector<http_backend> out;

	for (const auto &n : kNames) {
		if (has_http_backend(n.backend))
			out.push_back(n.backend);
	}
	return out;
}

static std::string name_of(const testing::TestParamInfo<http_backend> &info)
{
	for (const auto &n : kNames) {
		if (n.backend == info.param)
			return n.name;
	}
	return "unknown";
}

INSTANTIATE_TEST_SUITE_P(built, backend_test, testing::ValuesIn(built()),
			 name_of);

TEST(http_backend, is_there_or_says_so)
{
	EXPECT_TRUE(has_http_backend(http_backend::curl));
	for (const auto &n : kNames)
		EXPECT_EQ(make_http_client(n.backend) != nullptr,
			  has_http_backend(n.backend)) << n.name;
	EXPECT_FALSE(has_http_backend(static_cast<http_backend>(0)));
	EXPECT_EQ(make_http_client(static_cast<http_backend>(99)), nullptr);
}

static std::string answer(const std::string &body,
			  const std::string &headers = "")
{
	return "HTTP/1.1 200 OK\r\n" + headers + "Content-Length: " +
	       std::to_string(body.size()) + "\r\n\r\n" + body;
}

TEST_P(backend_test, gets_status_headers_and_body)
{
	std::string seen;
	http_server server([&](const std::string &r, int fd) {
		seen = r;
		http_server::send_all(fd, "HTTP/1.1 103 Early Hints\r\n"
				      "Link: </early>\r\n\r\n");
		http_server::send_all(fd, answer("hello", "X-Thing:  a b \r\n"
						 "Set-Cookie: id=1\r\n"));
		return true;
	});

	req.url = server.url("/path?q=1");
	req.headers = {{"User-Agent", "test"}, {"X-Empty", ""}};
	const error e = get(req);

	EXPECT_FALSE(e) << e.message();
	EXPECT_EQ(res.status, 200);
	EXPECT_EQ(sink.seen_status, 200);
	EXPECT_EQ(sink.body, "hello");
	ASSERT_NE(res.header("x-thing"), nullptr);
	EXPECT_EQ(*res.header("x-thing"), "a b");
	EXPECT_EQ(res.header("link"), nullptr) << "of the interim answer";
	EXPECT_EQ(seen.substr(0, 23), "GET /path?q=1 HTTP/1.1\r");
	EXPECT_NE(seen.find("\r\nUser-Agent: test\r\n"), std::string::npos);
	EXPECT_NE(seen.find("\r\nX-Empty:"), std::string::npos);

	/* Again: the same connection, and no cookie. */
	EXPECT_FALSE(get(req));
	EXPECT_EQ(seen.find("ookie"), std::string::npos);
	EXPECT_EQ(server.connections(), 1);
}

TEST_P(backend_test, forgets_the_headers_of_the_request_before)
{
	std::string seen;
	http_server server([&](const std::string &r, int fd) {
		seen = r;
		http_server::send_all(fd, answer("x"));
		return true;
	});

	req.url = server.url("/");
	req.headers = {{"X-First", "1"}};
	EXPECT_FALSE(get(req));
	req.headers.clear();
	EXPECT_FALSE(get(req));
	EXPECT_EQ(seen.find("X-First"), std::string::npos);
}

TEST_P(backend_test, sends_a_body)
{
	std::string seen;
	http_server server([&](const std::string &r, int fd) {
		seen += r;
		http_server::send_all(fd, answer("x"));
		return true;
	});

	req.url = server.url("/");
	req.method = http_method::post;
	EXPECT_FALSE(get(req));
	EXPECT_EQ(seen.substr(0, 7), "POST / ");
	EXPECT_NE(seen.find("Content-Length: 0\r\n"), std::string::npos);

	seen.clear();
	req.body = std::string("a\0b", 3);
	EXPECT_FALSE(get(req));
	EXPECT_NE(seen.find("Content-Length: 3\r\n"), std::string::npos);

	req.method = http_method::get;
	req.body.clear();
	seen.clear();
	EXPECT_FALSE(get(req));
	/* The body of the POST may arrive after its headers. */
	EXPECT_NE(seen.find("GET / "), std::string::npos);
}

TEST_P(backend_test, does_not_follow_redirects)
{
	std::atomic<int> requests{0};
	http_server server([&](const std::string &, int fd) {
		if (requests++ > 0) {
			http_server::send_all(fd, answer("the page at /b"));
			return true;
		}
		http_server::send_all(fd, "HTTP/1.1 302 Found\r\nLocation: /b"
				      "\r\nContent-Length: 0\r\n\r\n");
		return true;
	});

	req.url = server.url("/a");
	EXPECT_FALSE(get(req));
	EXPECT_EQ(res.status, 302);
	ASSERT_NE(res.header("Location"), nullptr);
	EXPECT_EQ(*res.header("Location"), "/b");
	EXPECT_EQ(requests, 1);
}

TEST_P(backend_test, an_error_status_is_an_answer)
{
	http_server server([](const std::string &, int fd) {
		http_server::send_all(fd, "HTTP/1.1 404 Not Found\r\n"
				      "Content-Length: 4\r\n\r\ngone");
		return true;
	});

	req.url = server.url("/");
	EXPECT_FALSE(get(req));
	EXPECT_EQ(res.status, 404);
	EXPECT_EQ(sink.body, "gone");
}

TEST_P(backend_test, stops_when_the_sink_does)
{
	http_server server([](const std::string &, int fd) {
		http_server::send_all(fd, answer(std::string(1 << 20, 'x')));
		return true;
	});

	req.url = server.url("/");
	sink.refuse = true;
	EXPECT_EQ(get(req).message(), "enough");
	sink.refuse = false;
	sink.throws = true;
	EXPECT_THROW(get(req), std::runtime_error);
	sink.throws = false;
	EXPECT_FALSE(get(req)) << "usable afterwards";
	EXPECT_EQ(sink.body.size(), 1u << 20);
}

TEST_P(backend_test, reports_a_body_that_is_cut_off)
{
	http_server server([](const std::string &, int fd) {
		http_server::send_all(fd, "HTTP/1.1 200 OK\r\n"
				      "Content-Length: 10\r\n\r\nhalf");
		return false;
	});

	req.url = server.url("/");
	EXPECT_EQ(get(req).code(), errc::network_failed);
}

TEST_P(backend_test, reports_that_nobody_listens)
{
	{
		http_server server([](const std::string &, int) {
			return false;
		});

		req.url = server.url("/");
	}
	EXPECT_EQ(get(req).code(), errc::network_failed);
}

TEST_P(backend_test, gives_up_after_the_total_timeout)
{
	std::atomic<bool> done{false};
	http_server server([&](const std::string &, int fd) {
		http_server::send_all(fd, "HTTP/1.1 200 OK\r\n"
				      "Content-Length: 1000\r\n\r\n");
		/* Never silent for long, but never finished either. */
		while (!done) {
			http_server::send_all(fd, "x");
			std::this_thread::sleep_for(20ms);
		}
		return false;
	});

	req.url = server.url("/");
	req.total_timeout = 200ms;
	EXPECT_EQ(get(req).code(), errc::timed_out);
	done = true;
}

TEST_P(backend_test, gives_up_on_a_transfer_that_stands_still)
{
	http_server server([](const std::string &, int fd) {
		char c;

		http_server::send_all(fd, "HTTP/1.1 200 OK\r\n"
				      "Content-Length: 1000\r\n\r\nx");
		/* Until the client hangs up. */
		return recv(fd, &c, 1, 0) > 0;
	});

	req.url = server.url("/");
	req.stall_timeout = 1s;
	EXPECT_EQ(get(req).code(), errc::timed_out);
}

TEST_P(backend_test, speaks_http_only)
{
	req.url = "file:///etc/passwd";
	EXPECT_EQ(get(req).code(), errc::invalid_url);
	EXPECT_EQ(sink.body, "");
}

/* A TLS server whose certificate nobody has signed. */
TEST_P(backend_test, refuses_a_certificate_it_cannot_check)
{
	char dir[] = "/tmp/libsocial-test-XXXXXX";
	int out[2];

	if (std::system("command -v openssl >/dev/null") != 0)
		GTEST_SKIP() << "no openssl program";
	ASSERT_NE(mkdtemp(dir), nullptr);

	const std::string in = std::string("cd ") + dir + " && ";

	ASSERT_EQ(std::system((in + "openssl req -x509 -newkey rsa:2048 "
			       "-nodes -keyout key -out cert -days 1 "
			       "-subj /CN=localhost -addext "
			       "subjectAltName=IP:127.0.0.1 2>/dev/null")
			      .c_str()), 0);
	ASSERT_EQ(pipe(out), 0);

	const pid_t pid = fork();

	if (pid == 0) {
		dup2(out[1], 1);
		close(out[0]);
		close(out[1]);
		if (chdir(dir) == 0)
			execlp("openssl", "openssl", "s_server", "-accept",
			       "127.0.0.1:0", "-key", "key", "-cert", "cert",
			       "-www", static_cast<char *>(nullptr));
		_exit(127);
	}
	close(out[1]);
	ASSERT_GT(pid, 0);

	/* It prints "ACCEPT 127.0.0.1:<port>". */
	std::string said;
	char c;

	while (said.find("ACCEPT") == std::string::npos || said.back() != '\n')
		if (read(out[0], &c, 1) == 1)
			said += c;
		else
			break;

	const std::size_t colon = said.rfind(':');

	EXPECT_NE(colon, std::string::npos) << said;
	if (colon != std::string::npos) {
		req.url = "https://127.0.0.1:" +
			std::to_string(std::atoi(&said[colon + 1])) + "/";

		const error e = get(req);

		EXPECT_EQ(e.code(), errc::tls_failed) << e.message();
		EXPECT_EQ(sink.body, "");
	}
	kill(pid, SIGTERM);
	waitpid(pid, nullptr, 0);
	close(out[0]);
	EXPECT_EQ(std::system((in + "rm key cert && rmdir " + dir).c_str()),
		  0);
}
