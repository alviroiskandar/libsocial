// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The section numbers are those of RFC 9112, HTTP/1.1.
 */
#include <libsocial/http/asio_answer.hpp>

/* Before it, zlib's functions take only data that they may write to. */
#define ZLIB_CONST
#include <zlib.h>

#include <algorithm>
#include <cstring>
#include <limits>

namespace libsocial {

static const std::size_t kBufferSize = 64u << 10;

/*
 * Headers, trailers and interim answers together. The largest headers seen
 * from a platform took 7 KiB.
 */
static const std::size_t kMaxSpent = 256u << 10;

/* What a line around a chunk may have for free: 16 digits and CR LF. */
static const std::size_t kChunkLine = 18;

static char to_lower(char c)
{
	return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool same_text(std::string_view a, std::string_view b)
{
	return a.size() == b.size() &&
	       std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
		       return to_lower(x) == to_lower(y);
	       });
}

bool is_header_name(std::string_view s)
{
	static const std::string_view kMarks = "!#$%&'*+-.^_`|~";

	return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) {
		const char l = to_lower(c);

		return (l >= 'a' && l <= 'z') || (c >= '0' && c <= '9') ||
		       kMarks.find(c) != std::string_view::npos;
	});
}

static std::string_view trim(std::string_view s)
{
	const std::size_t start = s.find_first_not_of(" \t");

	if (start == std::string_view::npos)
		return std::string_view();
	return s.substr(start, s.find_last_not_of(" \t") - start + 1);
}

/*
 * What the headers of that name list. Several headers are one list whose
 * parts are joined by commas.
 */
static std::vector<std::string_view> list_of(const http_response &res,
					     std::string_view name)
{
	std::vector<std::string_view> out;

	for (const http_header &h : res.headers) {
		if (!same_text(h.name, name))
			continue;

		std::string_view rest = h.value;

		for (;;) {
			const std::size_t comma = rest.find(',');

			out.push_back(trim(rest.substr(0, comma)));
			if (comma == std::string_view::npos)
				break;
			rest.remove_prefix(comma + 1);
		}
	}
	return out;
}

static bool lists(const http_response &res, std::string_view name,
		  std::string_view what)
{
	for (std::string_view s : list_of(res, name)) {
		if (same_text(s, what))
			return true;
	}
	return false;
}

/* Digits only: no sign, no space, nothing that does not fit. */
static bool parse_number(std::string_view s, unsigned int base,
			 std::uint64_t *out)
{
	const std::uint64_t max = std::numeric_limits<std::uint64_t>::max();
	std::uint64_t n = 0;

	if (s.empty())
		return false;
	for (char c : s) {
		const char l = to_lower(c);
		unsigned int digit = base;

		if (c >= '0' && c <= '9')
			digit = static_cast<unsigned int>(c - '0');
		else if (l >= 'a' && l <= 'f')
			digit = static_cast<unsigned int>(l - 'a') + 10;
		if (digit >= base || n > (max - digit) / base)
			return false;
		n = n * base + digit;
	}
	*out = n;
	return true;
}

namespace {

/* Undoes gzip or deflate on the way to another sink. */
class inflater : public http_sink {
public:
	inflater(http_sink &to, bool gzip, const std::string &name):
		to_(to), gzip_(gzip), name_(name)
	{
	}

	~inflater(void) override
	{
		if (started_)
			inflateEnd(&z_);
	}

	inflater(const inflater &) = delete;
	inflater &operator=(const inflater &) = delete;

	error write(const char *data, std::size_t size) override;

	/* After the last piece: whether that was the end. */
	error finish(void) const;

private:
	error broken(const char *what) const
	{
		return error(errc::network_failed, "the answer of " + name_ +
			     " " + what);
	}

	error start(void);
	error inflate_piece(const char *data, std::size_t size);

	http_sink		&to_;
	const bool		gzip_;
	const std::string	&name_;
	std::string		first_;
	z_stream		z_ = {};
	bool			started_ = false;
	bool			ended_ = false;
	char			out_[32u << 10];
};

} /* namespace */

/*
 * "deflate" is the format of zlib, but some servers send the data in it
 * without its header, as browsers accept.
 */
error inflater::start(void)
{
	int bits = MAX_WBITS + 16;

	if (!gzip_) {
		const unsigned int a = static_cast<unsigned char>(first_[0]);
		const unsigned int b = static_cast<unsigned char>(first_[1]);
		const bool zlib = (a & 15) == Z_DEFLATED && a >> 4 <= 7 &&
			(a * 256 + b) % 31 == 0;

		bits = zlib ? MAX_WBITS : -MAX_WBITS;
	}
	if (inflateInit2(&z_, bits) != Z_OK)
		return error(errc::internal, "zlib cannot be set up");
	started_ = true;
	return error();
}

error inflater::write(const char *data, std::size_t size)
{
	if (started_)
		return inflate_piece(data, size);

	const std::size_t n = std::min<std::size_t>(2 - first_.size(), size);

	first_.append(data, n);
	if (first_.size() < 2)
		return error();
	if (error e = start())
		return e;
	if (error e = inflate_piece(first_.data(), first_.size()))
		return e;
	return inflate_piece(data + n, size - n);
}

error inflater::inflate_piece(const char *data, std::size_t size)
{
	z_.next_in = reinterpret_cast<const Bytef *>(data);
	z_.avail_in = static_cast<uInt>(size);

	for (;;) {
		if (ended_) {
			if (z_.avail_in == 0)
				return error();
			/* A gzip file may be several, one after another. */
			if (!gzip_ || inflateReset(&z_) != Z_OK)
				return broken("goes on after the end of its "
					      "compressed data");
			ended_ = false;
		}
		z_.next_out = reinterpret_cast<Bytef *>(out_);
		z_.avail_out = sizeof(out_);

		const int rc = inflate(&z_, Z_NO_FLUSH);
		const std::size_t n = sizeof(out_) - z_.avail_out;

		if (rc != Z_OK && rc != Z_STREAM_END && rc != Z_BUF_ERROR)
			return broken("has compressed data that cannot be "
				      "read");
		if (n > 0) {
			if (error e = to_.write(out_, n))
				return e;
		}
		ended_ = rc == Z_STREAM_END;
		/* It can do nothing more without another piece. */
		if (rc == Z_BUF_ERROR)
			return error();
	}
}

error inflater::finish(void) const
{
	if (ended_ || (!started_ && first_.empty()))
		return error();
	return broken("ends within its compressed data");
}

answer_reader::answer_reader(byte_source &from, std::string name):
	from_(from), name_(std::move(name)), buffer_(new char[kBufferSize])
{
}

error answer_reader::broken(const char *what) const
{
	return error(errc::network_failed, "the answer of " + name_ + " " +
		     what);
}

/* Only when everything before is used up. */
error answer_reader::fill(void)
{
	std::size_t got = 0;

	begin_ = end_ = 0;
	if (error e = from_.read(buffer_.get(), kBufferSize, &got))
		return e;
	end_ = got;
	if (got > 0)
		begun_ = true;
	return error();
}

/*
 * A line that ends in CR LF, without that. A lone LF ends one for some
 * (2.2) and not for others, and is refused like a lone CR.
 *
 * What it has beyond the "free" bytes counts towards the limit.
 */
error answer_reader::read_line(std::size_t free)
{
	const std::size_t max = kMaxSpent - spent_ + free;

	line_.clear();
	for (;;) {
		if (begin_ == end_) {
			if (error e = fill())
				return e;
			if (begin_ == end_ && !begun_)
				return error(errc::network_failed, name_ +
					     " closed the connection without "
					     "an answer");
			if (begin_ == end_)
				return broken("is cut off");
		}

		const char *const at = &buffer_[begin_];
		const void *const lf = std::memchr(at, '\n', end_ - begin_);
		const std::size_t n = !lf ? end_ - begin_ :
			static_cast<std::size_t>(
				static_cast<const char *>(lf) - at) + 1;

		if (n > max - line_.size())
			return broken("has headers that are too large");
		line_.append(at, n);
		begin_ += n;
		if (lf)
			break;
	}
	if (line_.size() > free)
		spent_ += line_.size() - free;
	if (line_.size() < 2 || line_[line_.size() - 2] != '\r')
		return broken("has a line that does not end in CR LF");
	line_.resize(line_.size() - 2);
	if (line_.find_first_of(std::string_view("\r\0", 2)) !=
	    std::string::npos)
		return broken("has a control character in its headers");
	return error();
}

/* Up to the empty line after them. */
error answer_reader::read_fields(std::vector<http_header> *out)
{
	for (;;) {
		if (error e = read_line(0))
			return e;
		if (line_.empty())
			return error();

		/* An old way to go on with the value before it (5.2). */
		if (line_[0] == ' ' || line_[0] == '\t') {
			if (out->empty())
				return broken("has a header without a name");

			std::string &value = out->back().value;
			const std::string_view more = trim(line_);

			if (!value.empty() && !more.empty())
				value += ' ';
			value += more;
			continue;
		}

		const std::string_view line = line_;
		const std::size_t colon = line.find(':');

		if (colon == std::string_view::npos ||
		    !is_header_name(line.substr(0, colon)))
			return broken("has a header without a name");
		out->push_back({ std::string(line.substr(0, colon)),
				 std::string(trim(line.substr(colon + 1))) });
	}
}

/* "HTTP/1.1 200 OK"; the reason may be missing, and its space with it. */
error answer_reader::read_status(int *status)
{
	if (error e = read_line(0))
		return e;

	const std::string_view line = line_;
	std::uint64_t code = 0;

	if (line.size() < 12 || line.substr(0, 7) != "HTTP/1." ||
	    line[7] < '0' || line[7] > '9' || line[8] != ' ' ||
	    !parse_number(line.substr(9, 3), 10, &code) || code < 100 ||
	    (line.size() > 12 && line[12] != ' '))
		return broken("is not HTTP/1.1");
	old_ = line[7] == '0';
	*status = static_cast<int>(code);
	return error();
}

error answer_reader::read_head(http_response *res)
{
	do {
		res->headers.clear();
		if (error e = read_status(&res->status))
			return e;
		if (error e = read_fields(&res->headers))
			return e;
		/* What follows would not be HTTP any more. */
		if (res->status == 101)
			return broken("changes the protocol unasked");
	} while (res->status < 200);
	return error();
}

/* Where the body ends (6.3). */
error answer_reader::find_framing(const http_response &res)
{
	const std::vector<std::string_view> codings =
		list_of(res, "Transfer-Encoding");
	const std::vector<std::string_view> lengths =
		list_of(res, "Content-Length");

	keep_ = !lists(res, "Connection", "close") &&
		(!old_ || lists(res, "Connection", "keep-alive"));

	if (res.status == 204 || res.status == 304) {
		framing_ = framing::none;
	} else if (!codings.empty()) {
		/* Both are how one answer is made to look like two (6.1). */
		if (!lengths.empty())
			return broken("has two lengths");
		if (old_ || codings.size() != 1 ||
		    !same_text(codings[0], "chunked"))
			return broken("has a transfer encoding that was not "
				      "asked for");
		framing_ = framing::chunked;
	} else if (!lengths.empty()) {
		for (std::size_t i = 0; i < lengths.size(); i++) {
			std::uint64_t n = 0;

			if (!parse_number(lengths[i], 10, &n))
				return broken("has a length that is no "
					      "number");
			if (i > 0 && n != length_)
				return broken("has two lengths");
			length_ = n;
		}
		framing_ = framing::length;
	} else {
		framing_ = framing::until_close;
		keep_ = false;
	}
	return error();
}

error answer_reader::read_body(const http_response &res, http_sink &to)
{
	std::vector<std::string_view> codings;

	if (error e = find_framing(res))
		return e;
	if (framing_ == framing::none)
		return error();
	for (std::string_view s : list_of(res, "Content-Encoding")) {
		if (!s.empty() && !same_text(s, "identity"))
			codings.push_back(s);
	}
	if (codings.empty())
		return read_plain(to);

	const bool gzip = same_text(codings[0], "gzip") ||
		same_text(codings[0], "x-gzip");

	if (codings.size() > 1 || (!gzip && !same_text(codings[0], "deflate")))
		return broken("has a content encoding that was not asked "
			      "for");

	const std::unique_ptr<inflater> plain =
		std::make_unique<inflater>(to, gzip, name_);

	if (error e = read_plain(*plain))
		return e;
	return plain->finish();
}

/* Without the transfer encoding, but with the content's. */
error answer_reader::read_plain(http_sink &to)
{
	if (framing_ == framing::chunked)
		return read_chunks(to);
	if (framing_ == framing::length)
		return read_length(length_, to);

	for (;;) {
		if (begin_ == end_) {
			if (error e = fill())
				return e;
			if (begin_ == end_)
				return error();
		}

		const std::size_t at = begin_;

		begin_ = end_;
		if (error e = to.write(&buffer_[at], end_ - at))
			return e;
	}
}

error answer_reader::read_length(std::uint64_t left, http_sink &to)
{
	while (left > 0) {
		if (begin_ == end_) {
			if (error e = fill())
				return e;
			if (begin_ == end_)
				return broken("is cut off");
		}

		const std::size_t at = begin_;
		const std::size_t n = static_cast<std::size_t>(
			std::min<std::uint64_t>(left, end_ - begin_));

		begin_ += n;
		left -= n;
		if (error e = to.write(&buffer_[at], n))
			return e;
	}
	return error();
}

/* (7.1) */
error answer_reader::read_chunks(http_sink &to)
{
	for (;;) {
		std::uint64_t size = 0;

		if (error e = read_line(kChunkLine))
			return e;

		/* Extensions, after a semicolon, mean nothing to us. */
		const std::string_view line = line_;
		const std::size_t mark = line.find(';');
		std::string_view digits = line.substr(0, mark);

		if (mark != std::string_view::npos)
			digits = digits.substr(
				0, digits.find_last_not_of(" \t") + 1);
		if (!parse_number(digits, 16, &size))
			return broken("has a chunk without a size");
		if (size == 0)
			break;
		if (error e = read_length(size, to))
			return e;
		if (error e = read_line(kChunkLine))
			return e;
		if (!line_.empty())
			return broken("has a chunk that is longer than its "
				      "size");
	}

	/* The trailers, which nobody has asked for. */
	std::vector<http_header> trailers;

	return read_fields(&trailers);
}

} /* namespace libsocial */
