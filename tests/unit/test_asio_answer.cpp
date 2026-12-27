// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Answers of HTTP/1.1, right ones, wrong ones and endless ones.
 */
#include <libsocial/http/asio_answer.hpp>

#include <gtest/gtest.h>
#include <zlib.h>

#include <algorithm>
#include <cstring>

using namespace libsocial;

namespace {

/* Gives out a text in pieces, and then the end of the connection. */
class text_source : public byte_source {
public:
	text_source(std::string text, std::size_t piece):
		text_(std::move(text)), piece_(piece)
	{
	}

	error read(char *to, std::size_t size, std::size_t *got) override
	{
		*got = std::min({ size, piece_, text_.size() - at_ });
		std::memcpy(to, text_.data() + at_, *got);
		at_ += *got;
		return error();
	}

private:
	const std::string	text_;
	const std::size_t	piece_;
	std::size_t		at_ = 0;
};

/* Begins with a text and goes on with another one for ever. */
class endless_source : public byte_source {
public:
	endless_source(std::string first, std::string again):
		text_(std::move(first)), again_(std::move(again))
	{
	}

	error read(char *to, std::size_t size, std::size_t *got) override
	{
		while (text_.size() < size)
			text_ += again_;
		std::memcpy(to, text_.data(), size);
		text_.erase(0, size);
		*got = size;
		given += size;
		return error();
	}

	std::size_t	given = 0;

private:
	std::string		text_;
	const std::string	again_;
};

struct collect : http_sink {
	error write(const char *data, std::size_t size) override
	{
		EXPECT_GT(size, 0u);
		largest = std::max(largest, size);
		body.append(data, size);
		if (body.size() >= max)
			return error(errc::too_large, "enough");
		return error();
	}

	std::string	body;
	std::size_t	largest = 0;
	std::size_t	max = static_cast<std::size_t>(-1);
};

struct result {
	error		failure;
	http_response	res;
	std::string	body;
	bool		goes_on = false;
};

} /* namespace */

static result read_from(byte_source &from)
{
	answer_reader r(from, "test");
	collect sink;
	result out;

	out.failure = r.read_head(&out.res);
	if (!out.failure)
		out.failure = r.read_body(out.res, sink);
	out.body = sink.body;
	out.goes_on = r.can_go_on();
	return out;
}

/* Whole, and byte by byte: where a piece ends must not matter. */
static result read_text(const std::string &text)
{
	text_source whole(text, text.size() + 1);
	text_source bytes(text, 1);
	const result a = read_from(whole);
	const result b = read_from(bytes);

	EXPECT_EQ(a.failure.message(), b.failure.message()) << text;
	EXPECT_EQ(a.body, b.body) << text;
	EXPECT_EQ(a.res.status, b.res.status) << text;
	return a;
}

static std::string ok(const std::string &rest)
{
	return "HTTP/1.1 200 OK\r\n" + rest;
}

static std::string packed(const std::string &text, int bits)
{
	z_stream z = {};
	std::string out(text.size() + 100, '\0');

	EXPECT_EQ(deflateInit2(&z, 9, Z_DEFLATED, bits, 8, Z_DEFAULT_STRATEGY),
		  Z_OK);
	z.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(text.data()));
	z.avail_in = static_cast<uInt>(text.size());
	z.next_out = reinterpret_cast<Bytef *>(&out[0]);
	z.avail_out = static_cast<uInt>(out.size());
	EXPECT_EQ(deflate(&z, Z_FINISH), Z_STREAM_END);
	out.resize(out.size() - z.avail_out);
	deflateEnd(&z);
	return out;
}

static const int kGzip = MAX_WBITS + 16;
static const int kZlib = MAX_WBITS;
static const int kRaw = -MAX_WBITS;

TEST(answer, reads_a_body_with_a_length)
{
	const result r = read_text(ok("Content-Length: 5\r\nX: \t a b\t \r\n"
				      "Empty:\r\n\r\nhello"));

	EXPECT_FALSE(r.failure) << r.failure.message();
	EXPECT_EQ(r.res.status, 200);
	EXPECT_EQ(r.body, "hello");
	EXPECT_EQ(*r.res.header("x"), "a b");
	EXPECT_EQ(*r.res.header("empty"), "");
	EXPECT_TRUE(r.goes_on);
}

TEST(answer, reads_chunks)
{
	const result r = read_text(ok(
		"Transfer-Encoding: Chunked\r\n\r\n"
		"5\r\nhello\r\n"
		"00000000000000000000A;name=\"va;lue\"\r\n, 16 bytes\r\n"
		"1 ;x\r\n!\r\n"
		"0\r\nTrailer: 1\r\nAnother: 2\r\n\r\n"));

	EXPECT_FALSE(r.failure) << r.failure.message();
	EXPECT_EQ(r.body, "hello, 16 bytes!");
	EXPECT_EQ(r.res.header("trailer"), nullptr);
	EXPECT_TRUE(r.goes_on);
}

TEST(answer, reads_until_the_connection_closes)
{
	const result r = read_text(ok("\r\nall of it"));

	EXPECT_FALSE(r.failure) << r.failure.message();
	EXPECT_EQ(r.body, "all of it");
	EXPECT_FALSE(r.goes_on);
}

TEST(answer, passes_over_interim_answers)
{
	const result r = read_text(
		"HTTP/1.1 100 Continue\r\n\r\n"
		"HTTP/1.1 103 Early Hints\r\nLink: <a>\r\n"
		"Content-Length: 3\r\n\r\n" + ok("Content-Length: 1\r\n\r\nx"));

	EXPECT_FALSE(r.failure) << r.failure.message();
	EXPECT_EQ(r.res.status, 200);
	EXPECT_EQ(r.res.header("link"), nullptr);
	EXPECT_EQ(r.body, "x");
}

TEST(answer, some_have_no_body)
{
	for (const char *status : { "204 No Content", "304 Not Modified" }) {
		result r = read_text(std::string("HTTP/1.1 ") + status +
				     "\r\nContent-Length: 5\r\n\r\n");

		EXPECT_FALSE(r.failure) << r.failure.message();
		EXPECT_EQ(r.body, "");
		EXPECT_TRUE(r.goes_on);

		/* If one comes nevertheless, it is not the next answer. */
		r = read_text(std::string("HTTP/1.1 ") + status +
			      "\r\nContent-Length: 5\r\n\r\nHTTP/");
		EXPECT_FALSE(r.failure) << r.failure.message();
		EXPECT_EQ(r.body, "");
	}
}

TEST(answer, knows_whether_the_connection_goes_on)
{
	static const struct {
		const char	*head;
		bool		goes_on;
	} kCases[] = {
		{ "HTTP/1.1 200 OK\r\n", true },
		{ "HTTP/1.1 200\r\n", true },
		{ "HTTP/1.1 200 \r\n", true },
		{ "HTTP/1.2 200 OK\r\n", true },
		{ "HTTP/1.1 200 OK\r\nConnection: Close\r\n", false },
		{ "HTTP/1.1 200 OK\r\nConnection: a, close\r\n", false },
		{ "HTTP/1.1 200 OK\r\nConnection: a\r\nConnection: close\r\n",
		  false },
		{ "HTTP/1.0 200 OK\r\n", false },
		{ "HTTP/1.0 200 OK\r\nConnection: Keep-Alive\r\n", true },
	};

	for (const auto &c : kCases) {
		const std::string text = std::string(c.head) +
			"Content-Length: 1\r\n\r\nx";
		text_source whole(text, text.size());
		text_source more(text + "y", text.size() + 1);

		EXPECT_FALSE(read_text(text).failure) << c.head;
		EXPECT_EQ(read_from(whole).goes_on, c.goes_on) << c.head;
		EXPECT_FALSE(read_from(more).goes_on) << c.head;
	}
}

TEST(answer, joins_values_over_several_lines)
{
	const result r = read_text(ok("X: a\r\n  b \r\n \t\r\n\tc\r\n"
				      "Y:\r\n d\r\n"
				      "Content-Length: 0\r\n\r\n"));

	EXPECT_FALSE(r.failure) << r.failure.message();
	EXPECT_EQ(*r.res.header("x"), "a b c");
	EXPECT_EQ(*r.res.header("y"), "d");
}

TEST(answer, takes_the_same_length_twice)
{
	EXPECT_EQ(read_text(ok("Content-Length: 1\r\nContent-Length: 1, 1\r\n"
			       "\r\nx")).body, "x");
}

TEST(answer, refuses_what_is_no_answer)
{
	static const char *const kChunked = "Transfer-Encoding: chunked\r\n";
	const std::string cases[] = {
		"HTTP/2 200 OK\r\n\r\n",
		"HTTP/2.0 200 OK\r\n\r\n",
		"http/1.1 200 OK\r\n\r\n",
		"HTTP/1.1  200 OK\r\n\r\n",
		"HTTP/1.1 20 OK\r\n\r\n",
		"HTTP/1.1 2000 OK\r\n\r\n",
		"HTTP/1.1 -20 OK\r\n\r\n",
		"HTTP/1.1 099 OK\r\n\r\n",
		"HTTP/1.x 200 OK\r\n\r\n",
		"<html>an old server</html>\r\n",
		"\r\n" + ok("\r\n"),
		"HTTP/1.1 200 OK\nContent-Length: 0\n\n",
		"HTTP/1.1 101 Switching Protocols\r\nUpgrade: h2c\r\n\r\n",
		ok("Content-Length: 0\n\r\n"),
		ok("X: a\rb\r\n\r\n"),
		ok(std::string("X: a\0b\r\n\r\n", 10)),
		ok("no colon\r\n\r\n"),
		ok(": no name\r\n\r\n"),
		ok("Content-Length : 1\r\n\r\nx"),
		ok("a b: 1\r\n\r\n"),
		ok(" X: 1\r\n\r\n"),
		/* Lengths. */
		ok("Content-Length: 1\r\nContent-Length: 2\r\n\r\nxy"),
		ok("Content-Length: 1, 2\r\n\r\nxy"),
		ok("Content-Length: 1,\r\n\r\nx"),
		ok("Content-Length:\r\n\r\n"),
		ok("Content-Length: -1\r\n\r\n"),
		ok("Content-Length: +1\r\n\r\nx"),
		ok("Content-Length: 0x1\r\n\r\nx"),
		ok("Content-Length: 1 1\r\n\r\nx"),
		ok("Content-Length: 18446744073709551616\r\n\r\n"),
		ok("Content-Length: 99999999999999999999999999\r\n\r\n"),
		/* Encodings of the transfer. */
		ok(kChunked + std::string("Content-Length: 1\r\n\r\n"
					  "1\r\nx\r\n0\r\n\r\n")),
		ok("Transfer-Encoding: gzip, chunked\r\n\r\n0\r\n\r\n"),
		ok("Transfer-Encoding: chunked, chunked\r\n\r\n0\r\n\r\n"),
		ok("Transfer-Encoding: identity\r\n\r\nx"),
		ok("Transfer-Encoding: xchunked\r\n\r\n0\r\n\r\n"),
		ok("Transfer-Encoding:\r\n\r\nx"),
		std::string("HTTP/1.0 200 OK\r\n") + kChunked +
			"\r\n0\r\n\r\n",
		/* Chunks. */
		ok(kChunked + std::string("\r\nx\r\n")),
		ok(kChunked + std::string("\r\n\r\n")),
		ok(kChunked + std::string("\r\n-1\r\nx\r\n0\r\n\r\n")),
		ok(kChunked + std::string("\r\n 1\r\nx\r\n0\r\n\r\n")),
		ok(kChunked + std::string("\r\n 1;a\r\nx\r\n0\r\n\r\n")),
		ok(kChunked + std::string("\r\n1 \r\nx\r\n0\r\n\r\n")),
		ok(kChunked + std::string("\r\n0x1\r\nx\r\n0\r\n\r\n")),
		ok(kChunked + std::string("\r\n;a\r\nx\r\n0\r\n\r\n")),
		ok(kChunked + std::string("\r\n1\nx\r\n0\r\n\r\n")),
		ok(kChunked + std::string("\r\n1\r\nxy\r\n0\r\n\r\n")),
		ok(kChunked + std::string("\r\n1\r\nx0\r\n\r\n")),
		ok(kChunked + std::string("\r\n10000000000000000\r\nx")),
		ok(kChunked + std::string("\r\nffffffffffffffff\r\nx")),
		/* Ends too early. */
		"",
		"HTTP/1.1 200 OK",
		ok(""),
		ok("Content-Length: 1\r\n"),
		ok("Content-Length: 5\r\n\r\nhalf"),
		ok(kChunked + std::string("\r\n")),
		ok(kChunked + std::string("\r\n5\r\nhalf")),
		ok(kChunked + std::string("\r\n1\r\nx\r\n")),
		ok(kChunked + std::string("\r\n1\r\nx\r\n0\r\n")),
		ok(kChunked + std::string("\r\n1\r\nx\r\n0\r\nA: b\r\n")),
		/* Encodings of the content. */
		ok("Content-Encoding: br\r\nContent-Length: 1\r\n\r\nx"),
		ok("Content-Encoding: gzip, gzip\r\nContent-Length: 1\r\n\r\n"
		   "x"),
		ok("Content-Encoding: gzip\r\nContent-Length: 1\r\n\r\nx"),
		ok("Content-Encoding: gzip\r\nContent-Length: 5\r\n\r\nhello"),
		ok("Content-Encoding: deflate\r\nContent-Length: 5\r\n\r\n"
		   "hello"),
	};

	for (const std::string &text : cases) {
		const result r = read_text(text);

		EXPECT_EQ(r.failure.code(), errc::network_failed) << text;
		EXPECT_NE(r.failure.message(), "") << text;
	}
}

TEST(answer, undoes_the_encoding_of_the_content)
{
	std::string text;

	for (int i = 0; i < 20000; i++)
		text += std::to_string(i * 7919);

	const struct {
		const char	*name;
		std::string	data;
	} kCases[] = {
		{ "gzip", packed(text, kGzip) },
		{ "X-GZip", packed(text, kGzip) },
		{ "gzip", packed(text.substr(0, 99), kGzip) +
			  packed("", kGzip) + packed(text.substr(99), kGzip) },
		{ "deflate", packed(text, kZlib) },
		{ "deflate", packed(text, kRaw) },
		{ "identity", text },
	};

	for (const auto &c : kCases) {
		const std::string head = ok(std::string("Content-Encoding: ") +
			c.name + "\r\nContent-Length: " +
			std::to_string(c.data.size()) + "\r\n\r\n");
		const result r = read_text(head + c.data);

		EXPECT_FALSE(r.failure) << r.failure.message();
		EXPECT_TRUE(r.body == text) << c.name;

		if (c.data == text)
			continue;

		/* All of the answer is there, but not all of the data. */
		const std::string cut = c.data.substr(0, c.data.size() - 1);

		EXPECT_EQ(read_text(ok(std::string("Content-Encoding: ") +
				       c.name + "\r\n\r\n") + cut)
			  .failure.code(), errc::network_failed) << c.name;
		EXPECT_EQ(read_text(ok(std::string("Content-Encoding: ") +
				       c.name + "\r\n\r\n") + c.data + "junk")
			  .failure.code(), errc::network_failed) << c.name;
	}

	/* A redirect may have the header and no body. */
	EXPECT_FALSE(read_text(ok("Content-Encoding: gzip\r\n"
				  "Content-Length: 0\r\n\r\n")).failure);
}

TEST(answer, passes_on_a_bomb_in_pieces)
{
	/* 64 MiB in some 64 KiB. */
	const std::string bomb = packed(std::string(64u << 20, '\0'), kGzip);
	text_source from(ok("Content-Encoding: gzip\r\n\r\n") + bomb,
			 std::string::npos);
	answer_reader r(from, "test");
	http_response res;
	collect sink;

	sink.max = 1u << 20;
	EXPECT_LT(bomb.size(), 100u << 10);
	EXPECT_FALSE(r.read_head(&res));
	EXPECT_EQ(r.read_body(res, sink).message(), "enough");
	EXPECT_LT(sink.body.size(), 2u << 20);
	EXPECT_LE(sink.largest, 64u << 10);
}

TEST(answer, ends_what_is_endless)
{
	static const std::size_t kEnough = 512u << 10;
	static const struct {
		const char	*first;
		const char	*again;
	} kCases[] = {
		{ "", "x" },
		{ "", "\r\n" },
		{ "HTTP/1.1 200 ", "x" },
		{ "HTTP/1.1 200 OK\r\n", "a:\r\n" },
		{ "HTTP/1.1 200 OK\r\n", "a" },
		{ "HTTP/1.1 200 OK\r\nX: ", "a" },
		{ "HTTP/1.1 200 OK\r\nX: a\r\n", " \r\n" },
		{ "HTTP/1.1 200 OK\r\nX: a\r\n", " b\r\n" },
		{ "", "HTTP/1.1 100 Continue\r\n\r\n" },
		{ "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n",
		  "0" },
		{ "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n1;",
		  "a" },
		{ "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n",
		  "1;aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\r\nx\r\n" },
		{ "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n",
		  "a: b\r\n" },
	};

	for (const auto &c : kCases) {
		endless_source from(c.first, c.again);

		EXPECT_EQ(read_from(from).failure.code(), errc::network_failed)
			<< c.first << c.again;
		EXPECT_LT(from.given, kEnough) << c.first << c.again;
	}
}

/* The limit is for what is no body, however small the chunks are. */
TEST(answer, reads_many_chunks)
{
	std::string text = ok("Transfer-Encoding: chunked\r\n\r\n");

	for (int i = 0; i < 300000; i++)
		text += "1\r\nx\r\n";
	text += "0\r\n\r\n";

	text_source from(text, 65536);
	const result r = read_from(from);

	EXPECT_FALSE(r.failure) << r.failure.message();
	EXPECT_EQ(r.body.size(), 300000u);
}

TEST(answer, knows_whether_it_has_begun)
{
	text_source nothing("", 1);
	text_source something("H", 1);
	answer_reader a(nothing, "test");
	answer_reader b(something, "test");
	http_response res;

	EXPECT_TRUE(a.read_head(&res));
	EXPECT_FALSE(a.begun());
	EXPECT_TRUE(b.read_head(&res));
	EXPECT_TRUE(b.begun());
}
