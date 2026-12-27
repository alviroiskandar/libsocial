// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The Asio backend: HTTP/1.1 over TCP, with OpenSSL for https
 * (docs/design.md section 4, The Asio backend).
 *
 * The code reads from top to bottom, although Asio's operations are
 * asynchronous, which is what gives them a timeout: each is started, and
 * the io_context runs on the caller's thread until it is done or its time
 * is up.
 */
#include <libsocial/http/asio_answer.hpp>
#include <libsocial/http/asio_client.hpp>
#include <libsocial/http/asio_proxy.hpp>
#include <libsocial/util/url.hpp>

#include <asio.hpp>

#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include <fcntl.h>
#include <netdb.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <system_error>
#include <thread>

namespace libsocial {

using asio::ip::tcp;
using steady = std::chrono::steady_clock;

static const steady::time_point kNever = steady::time_point::max();

/* Connections that wait for another request, and how long they do. */
static const std::size_t kMaxIdle = 4;
static const std::chrono::seconds kMaxIdleTime(60);

/*
 * How long an address has for itself before the next one is tried beside
 * it: RFC 8305's "Connection Attempt Delay".
 */
static const std::chrono::milliseconds kNextAddress(250);
static const std::size_t kMaxAddresses = 16;

/* As much as a record of TLS holds. */
static const std::size_t kPiece = 16u << 10;

static steady::time_point after(std::chrono::milliseconds time)
{
	const steady::time_point now = steady::now();

	if (time.count() <= 0 ||
	    time >= std::chrono::duration_cast<std::chrono::milliseconds>(
			kNever - now))
		return kNever;
	return now + time;
}

namespace {

/* Shared with the thread, which may be the last to need it. */
struct lookup {
	std::mutex			lock;
	std::condition_variable		ready;
	bool				done = false;
	int				code = EAI_MEMORY;
	int				system = 0;	/* for EAI_SYSTEM */
	std::vector<tcp::endpoint>	found;
};

/*
 * A thread inherits the signals that are blocked when it is made. The
 * handlers of the program are not to run on ours.
 */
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

/* What getaddrinfo() returns; "system" is errno after it. */
static int look_up(const std::string &host, int port,
		   std::vector<tcp::endpoint> *out, int *system)
{
	const std::string service = std::to_string(port);
	addrinfo hints = {};
	addrinfo *list = nullptr;

	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_ADDRCONFIG | AI_NUMERICSERV;

	const int code = getaddrinfo(host.c_str(), service.c_str(), &hints,
				     &list);

	*system = errno;

	const std::unique_ptr<addrinfo, decltype(&freeaddrinfo)>
		keeper(code == 0 ? list : nullptr, freeaddrinfo);

	for (const addrinfo *a = keeper.get(); a; a = a->ai_next) {
		tcp::endpoint e;

		if ((a->ai_family != AF_INET && a->ai_family != AF_INET6) ||
		    a->ai_addrlen > e.capacity())
			continue;
		std::memcpy(e.data(), a->ai_addr, a->ai_addrlen);
		e.resize(a->ai_addrlen);
		out->push_back(e);
	}
	return code;
}

static void run_lookup(lookup *l, const std::string &host, int port)
{
	std::vector<tcp::endpoint> found;
	int code = EAI_MEMORY;
	int system = 0;

	try {
		code = look_up(host, port, &found, &system);
	} catch (const std::bad_alloc &) {
		/* The code says so already. */
	}

	const std::lock_guard<std::mutex> guard(l->lock);

	l->found = std::move(found);
	l->code = code;
	l->system = system;
	l->done = true;
	l->ready.notify_one();
}

/*
 * getaddrinfo() knows no timeout and cannot be broken off, so it runs on a
 * thread of its own. When the time is up the thread is left to itself: it
 * ends when the system's resolver gives up, and touches nothing but its
 * lookup. libcurl does the same. Asio's own resolver would keep the
 * program waiting for it at the latest when the client is destroyed.
 */
static error resolve(const std::string &host, int port,
		     steady::time_point until,
		     std::vector<tcp::endpoint> *out)
{
	asio::error_code ec;
	const asio::ip::address address = asio::ip::make_address(host, ec);

	if (!ec) {
		out->push_back(tcp::endpoint(
			address, static_cast<unsigned short>(port)));
		return error();
	}

	const std::shared_ptr<lookup> l = std::make_shared<lookup>();

	try {
		const signals_blocked blocked;

		std::thread([l, host, port] {
			run_lookup(l.get(), host, port);
		}).detach();
	} catch (const std::system_error &e) {
		return error(errc::internal, std::string("no thread to look "
			     "up a name: ") + e.what());
	}

	std::unique_lock<std::mutex> guard(l->lock);
	const auto is_done = [&l] { return l->done; };

	if (until == kNever)
		l->ready.wait(guard, is_done);
	else if (!l->ready.wait_until(guard, until, is_done))
		return error(errc::timed_out, "looking up " + host +
			     " takes too long");
	if (l->code == 0 && !l->found.empty()) {
		*out = std::move(l->found);
		return error();
	}

	std::string why = "it has no address";

	if (l->code == EAI_SYSTEM)
		why = std::generic_category().message(l->system);
	else if (l->code != 0)
		why = gai_strerror(l->code);
	return error(errc::network_failed, "cannot look up " + host + ": " +
		     why);
}

/*
 * Takes the families in turn, so that a network whose IPv6 leads nowhere
 * costs one delay and not one for each address (RFC 8305, section 4).
 */
static std::vector<tcp::endpoint> in_turn(std::vector<tcp::endpoint> all)
{
	const auto same = [&all](const tcp::endpoint &e) {
		return e.protocol() == all[0].protocol();
	};
	std::vector<tcp::endpoint> out;
	std::vector<tcp::endpoint> lists[2];

	for (const tcp::endpoint &e : all)
		lists[same(e) ? 0 : 1].push_back(e);
	for (std::size_t i = 0; i < all.size(); i++) {
		for (const std::vector<tcp::endpoint> &list : lists) {
			if (i < list.size() && out.size() < kMaxAddresses)
				out.push_back(list[i]);
		}
	}
	return out;
}

namespace {

/* Waits for Asio's operations, one at a time. */
class runner {
public:
	/* Throws when there are no descriptors for it. */
	runner(void) : io_(1) {}

	asio::io_context &io(void) { return io_; }

	/*
	 * "start" gets the handler for its operation. False when the time
	 * is up: the socket is closed then, which ends the operation.
	 */
	template <typename Start>
	bool run(tcp::socket &s, steady::time_point until, Start start)
	{
		asio::error_code ignored;

		done_ = false;
		start([this](const asio::error_code &ec, std::size_t n) {
			done_ = true;
			result = ec;
			size = n;
		});
		io_.restart();
		io_.run_until(until);
		if (done_)
			return true;
		s.close(ignored);
		io_.restart();
		io_.run();
		return false;
	}

	/* Of the operation before. */
	asio::error_code	result;
	std::size_t		size = 0;

private:
	/* Before the io_context, whose handlers write to it. */
	bool			done_ = false;
	asio::io_context	io_;
};

struct ssl_deleter {
	void operator()(SSL *s) const { SSL_free(s); }
	void operator()(SSL_CTX *c) const { SSL_CTX_free(c); }
};

/*
 * A connection, with or without TLS.
 *
 * OpenSSL works on two buffers in memory, and the bytes go between them
 * and the socket here, rather than in Asio's ssl::stream: that keeps what
 * it has read ahead to itself, while a connection may only be used again
 * when nothing is left over; it also gives a whole record the time that is
 * meant for a byte.
 */
class connection : public byte_source {
public:
	/* The name is that of the server, for messages. */
	connection(runner &r, tcp::socket s, std::string name):
		runner_(r), socket_(std::move(s)), name_(std::move(name))
	{
	}

	/* For everything from now on; "stall" is for each byte. */
	void set_time(steady::time_point until,
		      std::chrono::milliseconds stall)
	{
		until_ = until;
		stall_ = stall;
	}

	/* The host is what the certificate has to be for. */
	error start_tls(SSL_CTX *context, const std::string &host);

	error read(char *to, std::size_t size, std::size_t *got) override;
	error write(std::string_view data);

	/*
	 * Whether it is still open and nothing has come that nobody asked
	 * for, as far as one can know without waiting.
	 */
	bool is_quiet(void);

private:
	steady::time_point deadline(void) const
	{
		return std::min(until_, after(stall_));
	}

	error timed_out(void) const
	{
		return error(errc::timed_out, name_ + " takes too long");
	}

	error receive(char *to, std::size_t size, std::size_t *got);
	error transmit(const char *data, std::size_t size);
	error transmit_tls(void);
	template <typename Step> error run_tls(Step step, int *why);

	runner				&runner_;
	tcp::socket			socket_;
	const std::string		name_;
	std::unique_ptr<SSL, ssl_deleter>	ssl_;
	/* What came from the server and what goes to it; they are ssl_'s. */
	BIO				*in_ = nullptr;
	BIO				*out_ = nullptr;
	steady::time_point		until_ = kNever;
	std::chrono::milliseconds	stall_{0};
};

} /* namespace */

/* What the server sends as it is. */
error connection::receive(char *to, std::size_t size, std::size_t *got)
{
	if (!runner_.run(socket_, deadline(), [&](auto handler) {
		socket_.async_read_some(asio::buffer(to, size), handler);
	}))
		return timed_out();

	*got = runner_.size;
	if (runner_.result && runner_.result != asio::error::eof)
		return error(errc::network_failed, "reading from " + name_ +
			     " failed: " + runner_.result.message());
	return error();
}

error connection::transmit(const char *data, std::size_t size)
{
	while (size > 0) {
		if (!runner_.run(socket_, deadline(), [&](auto handler) {
			socket_.async_write_some(asio::buffer(data, size),
						 handler);
		}))
			return timed_out();
		if (runner_.result)
			return error(errc::network_failed, "writing to " +
				     name_ + " failed: " +
				     runner_.result.message());
		data += runner_.size;
		size -= runner_.size;
	}
	return error();
}

/* What OpenSSL has for the server. */
error connection::transmit_tls(void)
{
	char piece[kPiece];

	for (;;) {
		const int n = BIO_read(out_, piece, sizeof(piece));

		if (n <= 0)
			return error();
		if (error e = transmit(piece, static_cast<std::size_t>(n)))
			return e;
	}
}

/* The first of OpenSSL's errors on this thread; none are left behind. */
static std::string tls_reason(void)
{
	const char *reason = ERR_reason_error_string(ERR_peek_error());

	ERR_clear_error();
	return reason ? reason : "unknown reason";
}

/*
 * Repeats a function of OpenSSL's until it has got from the server what it
 * needs. *why is SSL_get_error()'s if it does not work out, and
 * SSL_ERROR_SYSCALL when the server hangs up.
 */
template <typename Step>
error connection::run_tls(Step step, int *why)
{
	char piece[kPiece];

	for (;;) {
		ERR_clear_error();

		const int rc = step();

		*why = SSL_get_error(ssl_.get(), rc);
		if (*why != SSL_ERROR_NONE && *why != SSL_ERROR_WANT_READ) {
			const std::string reason = tls_reason();

			/* The server may be told; what counts is why. */
			transmit_tls();
			return error(errc::network_failed, "the TLS "
				     "connection to " + name_ + " failed: " +
				     reason);
		}
		if (error e = transmit_tls())
			return e;
		if (*why == SSL_ERROR_NONE)
			return error();

		std::size_t got = 0;

		if (error e = receive(piece, sizeof(piece), &got))
			return e;
		if (got == 0) {
			*why = SSL_ERROR_SYSCALL;
			return error(errc::network_failed, name_ + " closed "
				     "the connection without ending TLS, so "
				     "something may be missing");
		}
		if (BIO_write(in_, piece, static_cast<int>(got)) !=
		    static_cast<int>(got))
			return error(errc::internal, "out of memory");
	}
}

error connection::start_tls(SSL_CTX *context, const std::string &host)
{
	asio::error_code not_an_address;

	asio::ip::make_address(host, not_an_address);
	ssl_.reset(SSL_new(context));
	in_ = BIO_new(BIO_s_mem());
	out_ = BIO_new(BIO_s_mem());
	if (!ssl_ || !in_ || !out_) {
		BIO_free(in_);
		BIO_free(out_);
		ERR_clear_error();
		return error(errc::internal, "out of memory");
	}
	SSL_set_bio(ssl_.get(), in_, out_);

	X509_VERIFY_PARAM *check = SSL_get0_param(ssl_.get());
	bool ready;

	X509_VERIFY_PARAM_set_hostflags(
		check, X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS |
		       X509_CHECK_FLAG_NEVER_CHECK_SUBJECT);
	if (not_an_address)
		ready = X509_VERIFY_PARAM_set1_host(check, host.data(),
						    host.size()) == 1 &&
			SSL_set_tlsext_host_name(ssl_.get(),
						 host.c_str()) == 1;
	else
		/* An address is never sent as the name of the server. */
		ready = X509_VERIFY_PARAM_set1_ip_asc(check,
						      host.c_str()) == 1;
	if (!ready) {
		ERR_clear_error();
		return error(errc::internal, "OpenSSL does not take " + host);
	}

	int why = SSL_ERROR_NONE;
	error e = run_tls([this] { return SSL_connect(ssl_.get()); }, &why);

	/* The connection was there; what failed is making it secure. */
	if (e && e.code() == errc::network_failed) {
		const long verdict = SSL_get_verify_result(ssl_.get());

		if (verdict != X509_V_OK)
			return error(errc::tls_failed, "the certificate of " +
				     name_ + " is refused: " +
				     X509_verify_cert_error_string(verdict));
		return error(errc::tls_failed, e.message());
	}
	/* The system's settings may allow a server to do without one. */
	if (!e && !SSL_get0_peer_certificate(ssl_.get()))
		return error(errc::tls_failed, name_ + " has no certificate");
	return e;
}

error connection::read(char *to, std::size_t size, std::size_t *got)
{
	*got = 0;
	if (!ssl_)
		return receive(to, size, got);

	int why = SSL_ERROR_NONE;
	error e = run_tls([&] {
		return SSL_read_ex(ssl_.get(), to, size, got);
	}, &why);

	/* The server has said that this is the end. */
	return why == SSL_ERROR_ZERO_RETURN ? error() : e;
}

error connection::write(std::string_view data)
{
	if (!ssl_)
		return transmit(data.data(), data.size());

	while (!data.empty()) {
		std::size_t n = 0;
		int why = SSL_ERROR_NONE;

		if (error e = run_tls([&] {
			return SSL_write_ex(ssl_.get(), data.data(),
					    std::min(data.size(), kPiece), &n);
		}, &why))
			return e;
		data.remove_prefix(n);
	}
	return error();
}

bool connection::is_quiet(void)
{
	char piece[kPiece];

	/* A server may send tickets after its answer, but not for ever. */
	for (int i = 0; i < 4; i++) {
		if (ssl_) {
			std::size_t n = 0;

			ERR_clear_error();

			const int rc = SSL_peek_ex(ssl_.get(), piece, 1, &n);
			const int why = SSL_get_error(ssl_.get(), rc);

			ERR_clear_error();
			/* What may be left is the beginning of a record. */
			if (why != SSL_ERROR_WANT_READ ||
			    BIO_ctrl_pending(in_) > 0 ||
			    SSL_has_pending(ssl_.get()) == 1)
				return false;
		}

		const ssize_t got = recv(socket_.native_handle(), piece,
					 sizeof(piece), MSG_DONTWAIT);

		if (got < 0)
			return errno == EAGAIN || errno == EWOULDBLOCK;
		if (got == 0 || !ssl_ ||
		    BIO_write(in_, piece, static_cast<int>(got)) != got)
			return false;
	}
	return false;
}

/*
 * Asio does not close its sockets when the program starts another one, and
 * a program that inherits one keeps the connection open.
 */
static void open_socket(tcp::socket *s, const tcp &protocol,
			asio::error_code *ec)
{
#ifdef __linux__
	const int fd = socket(protocol.family(), SOCK_STREAM | SOCK_CLOEXEC,
			      IPPROTO_TCP);

	if (fd < 0) {
		*ec = asio::error_code(errno,
				       asio::error::get_system_category());
		return;
	}
	s->assign(protocol, fd, *ec);
	if (*ec)
		close(fd);
#else
	/* Asio's own way, which also turns off SIGPIPE where it has to. */
	s->open(protocol, *ec);
	if (!*ec)
		fcntl(s->native_handle(), F_SETFD, FD_CLOEXEC);
#endif
}

namespace {

/* Kept by its handler, which may run later than connect_to(). */
struct attempt {
	explicit attempt(asio::io_context &io) : socket(io) {}

	tcp::socket		socket;
	asio::error_code	result;
	bool			done = false;
};

} /* namespace */

static std::shared_ptr<attempt> start_attempt(asio::io_context &io,
					      const tcp::endpoint &to)
{
	const std::shared_ptr<attempt> a = std::make_shared<attempt>(io);

	open_socket(&a->socket, to.protocol(), &a->result);
	if (a->result) {
		a->done = true;
		return a;
	}
	a->socket.async_connect(to, [a](const asio::error_code &ec) {
		a->result = ec;
		a->done = true;
	});
	return a;
}

/*
 * Tries the addresses in their order, but does not wait long for one
 * before it tries the next one beside it. The first to answer is taken.
 */
static error connect_to(asio::io_context &io,
			const std::vector<tcp::endpoint> &addresses,
			const std::string &name, steady::time_point until,
			tcp::socket *out)
{
	std::vector<std::shared_ptr<attempt>> attempts;
	std::shared_ptr<attempt> winner;
	steady::time_point next = steady::now();
	asio::error_code last;
	bool late = false;

	while (!winner) {
		const bool more = attempts.size() < addresses.size();
		const steady::time_point now = steady::now();
		std::size_t waiting = 0;

		for (const std::shared_ptr<attempt> &a : attempts) {
			if (!a->done)
				waiting++;
			else if (!a->result)
				winner = a;
			else
				last = a->result;
		}
		late = now >= until;
		if (winner || late || (!more && waiting == 0))
			break;
		if (more && (waiting == 0 || now >= next)) {
			attempts.push_back(start_attempt(
				io, addresses[attempts.size()]));
			next = now + kNextAddress;
			continue;
		}
		io.restart();
		io.run_one_until(more ? std::min(next, until) : until);
	}

	/* The handlers of the others run before this returns. */
	for (const std::shared_ptr<attempt> &a : attempts) {
		asio::error_code ignored;

		if (a != winner)
			a->socket.close(ignored);
	}
	io.restart();
	io.run();

	if (winner) {
		asio::error_code ignored;

		winner->socket.set_option(tcp::no_delay(true), ignored);
		*out = std::move(winner->socket);
		return error();
	}
	if (late)
		return error(errc::timed_out, "connecting to " + name +
			     " takes too long");
	return error(errc::network_failed, "cannot connect to " + name +
		     ": " + last.message());
}

static int port_of(const url &u)
{
	if (u.port() != 0)
		return u.port();
	return u.scheme() == "https" ? 443 : 80;
}

/* As in a URL, where the port of the scheme is left out. */
static std::string host_and_port(const url &u)
{
	return u.port() == 0 ? u.host() :
		u.host() + ":" + std::to_string(u.port());
}

/*
 * What goes before the body. Beside the headers of the caller it has only
 * those that HTTP needs, and the encodings that the body may come in.
 */
static error make_head(const http_request &req, const url &u,
		       const http_proxy &proxy, std::string *out)
{
	const bool to_proxy = !proxy.host.empty() && u.scheme() == "http";
	bool has_host = false;
	bool has_encoding = false;
	std::string headers;

	for (const http_header &h : req.headers) {
		if (!is_header_name(h.name) ||
		    h.value.find_first_of(std::string_view("\r\n\0", 3)) !=
		    std::string::npos)
			return error(errc::invalid_argument,
				     "a request header has no valid name, or a "
				     "line break or a null byte in its value");
		/* Two lengths make one request look like two. */
		if (same_text(h.name, "Content-Length") ||
		    same_text(h.name, "Transfer-Encoding"))
			return error(errc::invalid_argument, "the request "
				     "header " + h.name + " is not the "
				     "caller's to set");
		has_host |= same_text(h.name, "Host");
		has_encoding |= same_text(h.name, "Accept-Encoding");
		headers += h.name + (h.value.empty() ? ":" : ": ") + h.value +
			"\r\n";
	}

	*out = req.method == http_method::post ? "POST " : "GET ";
	if (to_proxy)
		*out += u.str();
	else
		*out += u.path() + (u.query().empty() ? "" : "?") + u.query();
	*out += " HTTP/1.1\r\n";
	if (!has_host)
		*out += "Host: " + host_and_port(u) + "\r\n";
	*out += headers;
	if (!has_encoding)
		*out += "Accept-Encoding: gzip, deflate\r\n";
	if (to_proxy && !proxy.authorization.empty())
		*out += "Proxy-Authorization: " + proxy.authorization +
			"\r\n";
	if (req.method == http_method::post)
		*out += "Content-Length: " + std::to_string(req.body.size()) +
			"\r\n";
	*out += "\r\n";
	return error();
}

/* Has the proxy pass on everything from now on, unread. */
static error open_tunnel(connection *c, const url &u, const http_proxy &proxy)
{
	const std::string to = u.host() + ":" + std::to_string(port_of(u));
	std::string head = "CONNECT " + to + " HTTP/1.1\r\nHost: " + to +
		"\r\n";
	answer_reader answer(*c, "the proxy");
	http_response res;

	if (!proxy.authorization.empty())
		head += "Proxy-Authorization: " + proxy.authorization + "\r\n";
	if (error e = c->write(head + "\r\n"))
		return e;
	if (error e = answer.read_head(&res))
		return e;
	if (res.status > 299)
		return error(errc::network_failed, "the proxy answers with "
			     "status " + std::to_string(res.status) +
			     " instead of connecting to " + u.host());
	/* The server waits for us, so this is not from it. */
	if (answer.has_more())
		return error(errc::network_failed, "the proxy sends something "
			     "before it is asked");
	return error();
}

/* nullptr when OpenSSL cannot be set up. */
static SSL_CTX *make_context(void)
{
	static const unsigned char kProtocols[] = "\x08http/1.1";
	std::unique_ptr<SSL_CTX, ssl_deleter>
		c(SSL_CTX_new(TLS_client_method()));

	if (!c)
		return nullptr;
	SSL_CTX_set_verify(c.get(), SSL_VERIFY_PEER, nullptr);
	SSL_CTX_set_options(c.get(), SSL_OP_NO_RENEGOTIATION);
	/* No less than the system asks for, which may be more. */
	if (SSL_CTX_get_min_proto_version(c.get()) < TLS1_2_VERSION &&
	    SSL_CTX_set_min_proto_version(c.get(), TLS1_2_VERSION) != 1)
		return nullptr;
	/* This one returns 0 when it works. */
	if (SSL_CTX_set_default_verify_paths(c.get()) != 1 ||
	    SSL_CTX_set_alpn_protos(c.get(), kProtocols,
				    sizeof(kProtocols) - 1) != 0)
		return nullptr;
	return c.release();
}

namespace {

class asio_http_client : public http_client {
public:
	error send(const http_request &req, http_sink &body,
		   http_response *res) override;

private:
	struct idle_connection {
		std::string			key;
		steady::time_point		until;
		std::unique_ptr<connection>	c;
	};

	error open(const url &u, const http_proxy &proxy,
		   steady::time_point until, std::unique_ptr<connection> *out);
	std::unique_ptr<connection> take(const std::string &key);
	void keep(const std::string &key, std::unique_ptr<connection> c);

	/* The connections are made with it, so it goes after them. */
	runner					runner_;
	/* Made for the first https request. */
	std::unique_ptr<SSL_CTX, ssl_deleter>	context_;
	/* The one that was used last is at the end. */
	std::vector<idle_connection>		idle_;
};

} /* namespace */

error asio_http_client::open(const url &u, const http_proxy &proxy,
			     steady::time_point until,
			     std::unique_ptr<connection> *out)
{
	const bool direct = proxy.host.empty();
	const std::string &host = direct ? u.host() : proxy.host;
	const int port = direct ? port_of(u) : proxy.port;
	std::vector<tcp::endpoint> addresses;
	tcp::socket socket(runner_.io());

	if (error e = resolve(host, port, until, &addresses))
		return e;
	if (error e = connect_to(runner_.io(), in_turn(std::move(addresses)),
				 (direct ? "" : "the proxy ") + host + ":" +
				 std::to_string(port), until, &socket))
		return e;

	std::unique_ptr<connection> c = std::make_unique<connection>(
		runner_, std::move(socket), u.host());

	c->set_time(until, std::chrono::milliseconds(0));
	if (u.scheme() == "https") {
		if (!context_)
			context_.reset(make_context());
		if (!context_) {
			ERR_clear_error();
			return error(errc::internal,
				     "OpenSSL cannot be set up");
		}
		if (!direct) {
			if (error e = open_tunnel(c.get(), u, proxy))
				return e;
		}
		if (error e = c->start_tls(context_.get(), u.host()))
			return e;
	}
	*out = std::move(c);
	return error();
}

/* One that is still good, or nullptr. */
std::unique_ptr<connection> asio_http_client::take(const std::string &key)
{
	const steady::time_point now = steady::now();
	std::unique_ptr<connection> found;

	idle_.erase(std::remove_if(idle_.begin(), idle_.end(),
				   [now](const idle_connection &i) {
					   return now >= i.until;
				   }), idle_.end());
	for (std::size_t i = idle_.size(); i-- > 0 && !found;) {
		if (idle_[i].key != key)
			continue;
		if (idle_[i].c->is_quiet())
			found = std::move(idle_[i].c);
		idle_.erase(idle_.begin() + static_cast<std::ptrdiff_t>(i));
	}
	return found;
}

void asio_http_client::keep(const std::string &key,
			    std::unique_ptr<connection> c)
{
	if (idle_.size() >= kMaxIdle)
		idle_.erase(idle_.begin());
	idle_.push_back({ key, steady::now() + kMaxIdleTime, std::move(c) });
}

error asio_http_client::send(const http_request &req, http_sink &body,
			     http_response *res)
{
	const steady::time_point until = after(req.total_timeout);
	const bool post = req.method == http_method::post;
	http_proxy proxy;
	std::string head;
	url u;

	*res = http_response();
	if (!url::parse(req.url, &u))
		return error(errc::invalid_url,
			     "the address is not a valid http or https URL");
	if (error e = proxy_from_environment(u, &proxy))
		return e;
	if (error e = make_head(req, u, proxy, &head))
		return e;
	if (post)
		head += req.body;

	const std::string key = u.scheme() + " " + host_and_port(u) + " " +
		proxy.host + " " + std::to_string(proxy.port) + " " +
		proxy.authorization;
	std::unique_ptr<connection> c = take(key);
	bool may_be_closed = c != nullptr;

	for (;;) {
		if (!c) {
			if (error e = open(u, proxy, std::min(
					until, after(req.connect_timeout)),
					   &c))
				return e;
		}
		c->set_time(until, req.stall_timeout);

		answer_reader answer(*c, u.host());
		error e = c->write(head);
		const bool sent = !e;

		/*
		 * A server that does not want all of a request may answer
		 * and hang up before it has read it.
		 */
		if (e.code() != errc::timed_out) {
			error got = answer.read_head(res);

			if (sent || !got)
				e = std::move(got);
		}

		/*
		 * The server may have closed a connection that waited while
		 * the request was on its way. It has done nothing with it
		 * then, but only a GET does no harm if it has.
		 */
		if (e && may_be_closed && !post && !answer.begun() &&
		    e.code() == errc::network_failed) {
			c.reset();
			may_be_closed = false;
			*res = http_response();
			continue;
		}
		if (e)
			return e;
		if (error e2 = answer.read_body(*res, body))
			return e2;
		if (sent && answer.can_go_on())
			keep(key, std::move(c));
		return error();
	}
}

std::unique_ptr<http_client> make_asio_http_client(void)
{
	try {
		return std::make_unique<asio_http_client>();
	} catch (const std::system_error &) {
		return nullptr;
	}
}

} /* namespace libsocial */
