// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * A program that is linked to libsocial.so alone, as those of its users
 * are. Whether crnet works depends on the order in which the libraries of
 * a process come, which is another one in the other tests: they have the
 * library's objects in them.
 */
#include <libsocial/http.hpp>

#include "http_server.hpp"

#include <cstdio>

using namespace libsocial;

namespace {

struct collect : http_sink {
	error write(const char *data, std::size_t size) override
	{
		body.append(data, size);
		return error();
	}

	std::string	body;
};

} /* namespace */

int main(void)
{
	http_server server([](const std::string &, int fd) {
		http_server::send_all(fd, "HTTP/1.1 200 OK\r\n"
				      "Content-Length: 2\r\n\r\nok");
		return true;
	});
	const auto client = make_http_client(http_backend::crnet);
	http_request req;
	http_response res;
	collect sink;

	if (!client) {
		std::puts("libcrnet.so cannot be loaded");
		return 1;
	}
	unsetenv("http_proxy");
	unsetenv("all_proxy");
	unsetenv("ALL_PROXY");
	req.url = server.url("/");
	req.total_timeout = std::chrono::seconds(10);

	const error e = client->send(req, sink, &res);

	std::printf("%d %s %s\n", res.status, sink.body.c_str(),
		    e.message().c_str());
	return res.status == 200 && sink.body == "ok" ? 0 : 1;
}
