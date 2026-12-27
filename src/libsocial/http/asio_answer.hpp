// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Reads the answers of HTTP/1.1 for the client made with Asio
 * (docs/design.md section 4, The Asio backend). Nothing of Asio is in
 * here: the bytes may come from anywhere.
 *
 * It is strict. Where an answer could be read in two ways, such as one
 * with two lengths, somebody between the server and here may have read it
 * in the other: that is an error, not a guess.
 */
#ifndef LIBSOCIAL__HTTP__ASIO_ANSWER__HPP
#define LIBSOCIAL__HTTP__ASIO_ANSWER__HPP

#include <libsocial/http.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace libsocial {

/* Whether they are the same but for the case of ASCII letters. */
bool same_text(std::string_view a, std::string_view b);

/* Whether it can be the name of a header. */
bool is_header_name(std::string_view s);

/* What a server sends, as it arrives. */
class byte_source {
public:
	virtual ~byte_source(void) = default;

	/*
	 * Waits until there is something, and returns no more than that.
	 * Nothing at all is the end of the connection.
	 */
	virtual error read(char *to, std::size_t size, std::size_t *got) = 0;
};

/* One answer: first its head, then its body. */
class answer_reader {
public:
	/* The name is that of the server, for messages. */
	answer_reader(byte_source &from, std::string name);

	/*
	 * Reads the status and the headers. Interim answers, such as "103
	 * Early Hints", are passed over.
	 */
	error read_head(http_response *res);

	/*
	 * Reads the rest and passes it on without its encodings, of which
	 * it knows gzip and deflate. An error of the sink's is returned as
	 * it is.
	 */
	error read_body(const http_response &res, http_sink &to);

	/* Whether a byte of the answer has come. */
	bool begun(void) const { return begun_; }

	/*
	 * Whether something has come that no longer belongs to what was
	 * read.
	 */
	bool has_more(void) const { return begin_ != end_; }

	/* Whether another request may be sent after this answer. */
	bool can_go_on(void) const { return keep_ && !has_more(); }

private:
	enum class framing {
		none,		/* no body, whatever the headers say */
		length,
		chunked,
		until_close,
	};

	error broken(const char *what) const;
	error fill(void);
	error read_line(std::size_t free);
	error read_fields(std::vector<http_header> *out);
	error read_status(int *status);
	error find_framing(const http_response &res);
	error read_plain(http_sink &to);
	error read_length(std::uint64_t left, http_sink &to);
	error read_chunks(http_sink &to);

	byte_source		&from_;
	const std::string	name_;

	const std::unique_ptr<char[]>	buffer_;
	std::size_t			begin_ = 0;
	std::size_t			end_ = 0;

	std::string	line_;
	/* How much the server has sent that is no body. */
	std::size_t	spent_ = 0;

	framing		framing_ = framing::none;
	std::uint64_t	length_ = 0;
	bool		old_ = false;	/* HTTP/1.0 */
	bool		begun_ = false;
	bool		keep_ = false;
};

} /* namespace libsocial */

#endif /* #ifndef LIBSOCIAL__HTTP__ASIO_ANSWER__HPP */
