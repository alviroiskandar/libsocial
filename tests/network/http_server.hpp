// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * An HTTP server on the loopback interface that sends what a test tells
 * it to, right or wrong.
 */
#ifndef LIBSOCIAL__TESTS__HTTP_SERVER__HPP
#define LIBSOCIAL__TESTS__HTTP_SERVER__HPP

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <functional>
#include <stdexcept>
#include <string>
#include <thread>

class http_server {
public:
	/* Gets a request, writes to the socket; false hangs up. */
	using handler = std::function<bool(const std::string &req, int fd)>;

	explicit http_server(handler h) : handler_(std::move(h))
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
		port_ = ntohs(at.sin_port);
		thread_ = std::thread([this] { serve(); });
	}

	~http_server(void)
	{
		stop_ = true;
		shutdown(listen_, SHUT_RDWR);
		if (client_ >= 0)
			shutdown(client_, SHUT_RDWR);
		thread_.join();
		close(listen_);
	}

	std::string url(const std::string &path) const
	{
		return "http://127.0.0.1:" + std::to_string(port_) + path;
	}

	/* How many connections were made. */
	int connections(void) const { return connections_; }

	static void send_all(int fd, const std::string &data)
	{
		std::size_t at = 0;

		while (at < data.size()) {
			const ssize_t n = send(fd, &data[at], data.size() - at,
					       MSG_NOSIGNAL);

			if (n <= 0)
				return;
			at += static_cast<std::size_t>(n);
		}
	}

private:
	void serve(void)
	{
		while (!stop_) {
			const int fd = accept(listen_, nullptr, nullptr);

			if (fd < 0)
				return;
			client_ = fd;
			connections_++;
			while (!stop_) {
				std::string req;
				char buf[4096];

				while (req.find("\r\n\r\n") ==
				       std::string::npos) {
					const ssize_t n = recv(fd, buf,
							       sizeof(buf), 0);

					if (n <= 0)
						break;
					req.append(buf,
						   static_cast<std::size_t>(n));
				}
				if (req.empty() || !handler_(req, fd))
					break;
			}
			client_ = -1;
			close(fd);
		}
	}

	handler			handler_;
	int			listen_ = -1;
	int			port_ = 0;
	std::atomic<int>	client_{-1};
	std::atomic<int>	connections_{0};
	std::atomic<bool>	stop_{false};
	std::thread		thread_;
};

#endif /* #ifndef LIBSOCIAL__TESTS__HTTP_SERVER__HPP */
