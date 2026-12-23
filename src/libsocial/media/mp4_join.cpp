// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * The boxes and their fields are those of ISO/IEC 14496-12.
 */
#include <libsocial/media/mp4_join.hpp>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <vector>

namespace libsocial {

/* An index of a fragment has some hundred bytes, that of a file some more. */
static const std::uint64_t kMaxIndex = 16u << 20;

/* Some 40 hours of picture and sound. */
static const std::size_t kMaxSamples = 10000000;

static const std::uint32_t kMovieTimescale = 1000;

namespace {

/* Thrown and caught in this file only. */
struct malformed {
	const char	*what;
};

class input_file {
public:
	explicit input_file(const std::string &path) :
		fd_(open(path.c_str(), O_RDONLY | O_CLOEXEC))
	{
		struct stat st;

		if (fd_ >= 0 && fstat(fd_, &st) == 0)
			size_ = static_cast<std::uint64_t>(st.st_size);
	}

	~input_file(void)
	{
		if (fd_ >= 0)
			close(fd_);
	}

	input_file(const input_file &) = delete;
	input_file &operator=(const input_file &) = delete;

	std::uint64_t size(void) const { return size_; }

	std::string read(std::uint64_t at, std::uint64_t size) const
	{
		std::string out(size, '\0');
		std::uint64_t done = 0;

		if (at > size_ || size > size_ - at)
			throw malformed{ "a box goes past the end" };
		while (done < size) {
			const ssize_t n = pread(fd_, &out[done], size - done,
						static_cast<off_t>(at + done));

			if (n < 0 && errno == EINTR)
				continue;
			if (n <= 0)
				throw malformed{ "it cannot be read" };
			done += static_cast<std::uint64_t>(n);
		}
		return out;
	}

private:
	int		fd_;
	std::uint64_t	size_ = 0;
};

/* Reads numbers off the front of a box, and never past its end. */
class fields {
public:
	explicit fields(std::string_view data) : data_(data) {}

	std::string_view bytes(std::uint64_t n)
	{
		if (n > data_.size())
			throw malformed{ "a box is too short" };

		const std::string_view out = data_.substr(0, n);

		data_.remove_prefix(n);
		return out;
	}

	std::uint64_t number(int n)
	{
		std::uint64_t v = 0;

		for (char c : bytes(static_cast<std::uint64_t>(n)))
			v = v << 8 | static_cast<unsigned char>(c);
		return v;
	}

	std::uint32_t u32(void)
	{
		return static_cast<std::uint32_t>(number(4));
	}

	std::size_t left(void) const { return data_.size(); }

private:
	std::string_view	data_;
};

struct sample {
	std::uint32_t	size;
	std::uint32_t	duration;
	std::int64_t	shift;	/* from decoding to showing it */
	bool		sync;	/* can be shown without the ones before */
};

/* Samples that lie one after the other in the input. */
struct chunk {
	std::uint64_t	at;
	std::uint64_t	size;
	std::uint64_t	time;	/* of the first one, in the track's scale */
	std::size_t	samples;
	std::uint64_t	out = 0;	/* where it goes, within the data */
};

struct track {
	std::string		hdlr, header, dinf, stsd;	/* whole boxes */
	std::string		look;	/* the end of "tkhd": size, volume */
	std::string		language;
	std::uint32_t		timescale = 0;
	std::uint32_t		id = 0;
	std::uint64_t		duration = 0;

	/* What comes before the beginning, as encoders of sound add it. */
	std::uint64_t		skip = 0;

	std::uint32_t		default_duration = 0;
	std::uint32_t		default_size = 0;
	std::uint32_t		default_flags = 0;
	std::vector<sample>	samples;
	std::vector<chunk>	chunks;
};

} /* namespace */

/* The first box of a type among those in "data", with or without header. */
static std::string_view find_box(std::string_view data, const char *type,
				 bool with_header = false)
{
	while (data.size() >= 8) {
		fields f(data);
		const std::uint64_t size = f.u32();
		const std::string_view name = f.bytes(4);

		if (size < 8 || size > data.size())
			throw malformed{ "a box has a wrong size" };
		if (name == type)
			return with_header ? data.substr(0, size) :
				data.substr(8, size - 8);
		data.remove_prefix(size);
	}
	return std::string_view();
}

static std::string_view need_box(std::string_view data, const char *type,
				 bool with_header = false)
{
	const std::string_view out = find_box(data, type, with_header);

	if (!out.data())
		throw malformed{ "a box is missing" };
	return out;
}

static void read_edit(std::string_view trak, track *t)
{
	const std::string_view edts = find_box(trak, "edts");

	if (!edts.data())
		return;

	fields f(need_box(edts, "elst"));
	const int width = f.number(1) == 1 ? 8 : 4;

	f.number(3);
	if (f.u32() != 1)
		throw malformed{ "it has several edits" };
	f.number(width);
	t->skip = f.number(width);
	if (f.u32() != 0x10000 || t->skip >= std::uint64_t(1) << 31)
		throw malformed{ "it has an edit of another kind" };
}

static void read_moov(std::string_view moov, track *t)
{
	const std::string_view trak = need_box(moov, "trak");
	const std::string_view mdia = need_box(trak, "mdia");
	const std::string_view minf = need_box(mdia, "minf");
	const std::string_view tkhd = need_box(trak, "tkhd");
	fields mdhd(need_box(mdia, "mdhd"));
	fields trex(need_box(need_box(moov, "mvex"), "trex"));
	fields id(tkhd);

	t->hdlr = need_box(mdia, "hdlr", true);
	t->header = find_box(minf, "vmhd", true);
	if (t->header.empty())
		t->header = need_box(minf, "smhd", true);
	t->dinf = need_box(minf, "dinf", true);
	t->stsd = need_box(need_box(minf, "stbl"), "stsd", true);

	/* The times before these are 8 bytes long in version 1. */
	const std::uint64_t wide = id.number(1);

	id.number(3);
	id.bytes(wide == 1 ? 16 : 8);
	t->id = id.u32();
	if (tkhd.size() < 60)
		throw malformed{ "a box is too short" };
	t->look = tkhd.substr(tkhd.size() - 60);

	const std::uint64_t version = mdhd.number(1);

	mdhd.number(3);
	mdhd.bytes(version == 1 ? 16 : 8);
	t->timescale = mdhd.u32();
	mdhd.bytes(version == 1 ? 8 : 4);
	t->language = mdhd.bytes(4);
	if (t->timescale == 0)
		throw malformed{ "it has no measure of time" };

	trex.bytes(12);
	t->default_duration = trex.u32();
	t->default_size = trex.u32();
	t->default_flags = trex.u32();
	read_edit(trak, t);
}

/* One "trun", whose samples follow each other from "at" on. */
static std::uint64_t read_run(std::string_view trun, std::uint64_t base,
			      std::uint64_t at, std::uint32_t duration,
			      std::uint32_t size, std::uint32_t sample_flags,
			      track *t)
{
	fields f(trun);
	const std::uint32_t head = f.u32();
	const std::uint32_t flags = head & 0xffffff;
	const bool is_signed = head >> 24 != 0;
	const std::uint32_t count = f.u32();
	chunk c = {};

	if (flags & 0x1)
		at = base + static_cast<std::uint64_t>(
				static_cast<std::int32_t>(f.u32()));

	std::uint32_t first = sample_flags;

	if (flags & 0x4)
		first = f.u32();
	if (count > kMaxSamples - t->samples.size())
		throw malformed{ "it has too many samples" };

	c.at = at;
	c.time = t->duration;
	c.samples = count;
	for (std::uint32_t i = 0; i < count; i++) {
		sample s;
		std::uint32_t own = i == 0 ? first : sample_flags;

		s.duration = flags & 0x100 ? f.u32() : duration;
		s.size = flags & 0x200 ? f.u32() : size;
		if (flags & 0x400)
			own = f.u32();
		s.shift = 0;
		if (flags & 0x800) {
			const std::uint32_t v = f.u32();

			s.shift = is_signed ? static_cast<std::int32_t>(v) :
				static_cast<std::int64_t>(v);
		}
		s.sync = !(own & 0x10000);
		c.size += s.size;
		t->duration += s.duration;
		t->samples.push_back(s);
	}
	if (count > 0)
		t->chunks.push_back(c);
	return at + c.size;
}

static void read_moof(std::string_view moof, std::uint64_t moof_at, track *t)
{
	const std::string_view traf = need_box(moof, "traf");
	fields tfhd(need_box(traf, "tfhd"));
	fields tfdt(need_box(traf, "tfdt"));
	const std::uint32_t flags = tfhd.u32() & 0xffffff;
	std::uint64_t base = moof_at;
	std::uint32_t duration = t->default_duration;
	std::uint32_t size = t->default_size;
	std::uint32_t sample_flags = t->default_flags;

	if (tfhd.u32() != t->id)
		throw malformed{ "a fragment is of another track" };
	if (flags & 0x1)
		base = tfhd.number(8);
	if (flags & 0x2)
		tfhd.u32();
	if (flags & 0x8)
		duration = tfhd.u32();
	if (flags & 0x10)
		size = tfhd.u32();
	if (flags & 0x20)
		sample_flags = tfhd.u32();

	const std::uint64_t version = tfdt.number(1);

	tfdt.number(3);
	if (tfdt.number(version == 1 ? 8 : 4) != t->duration)
		throw malformed{ "a fragment is missing" };

	std::uint64_t at = base;

	for (std::string_view rest = traf; rest.size() >= 8;) {
		const std::uint64_t n = fields(rest).u32();

		/* find_box() has checked the sizes above. */
		if (n < 8 || n > rest.size())
			throw malformed{ "a box has a wrong size" };
		if (rest.substr(4, 4) == "trun")
			at = read_run(rest.substr(8, n - 8), base, at,
				      duration, size, sample_flags, t);
		rest.remove_prefix(n);
	}
}

static track read_track(const input_file &in)
{
	bool has_moov = false;
	std::uint64_t at = 0;
	track t;

	while (at < in.size()) {
		const std::string head = in.read(at, 8);
		const std::string type = head.substr(4);
		std::uint64_t size = fields(head).u32(), start = 8;

		if (size == 1) {
			size = fields(in.read(at + 8, 8)).number(8);
			start = 16;
		}
		if (size < start || size > in.size() - at)
			throw malformed{ "it is cut off" };
		if (type == "moov" || type == "moof") {
			if (size > kMaxIndex)
				throw malformed{ "an index is too large" };

			const std::string box = in.read(at + start,
							size - start);

			if (type == "moov") {
				read_moov(box, &t);
				has_moov = true;
			} else if (has_moov) {
				read_moof(box, at, &t);
			}
		}
		at += size;
	}
	if (t.samples.empty())
		throw malformed{ "it has no fragments" };
	for (const chunk &c : t.chunks) {
		if (c.at > in.size() || c.size > in.size() - c.at)
			throw malformed{ "it lacks some of its data" };
	}
	if (t.duration <= t.skip || t.duration >> 32)
		throw malformed{ "its length makes no sense" };
	return t;
}

static std::string be(std::uint64_t v, int bytes = 4)
{
	std::string out;

	while (bytes-- > 0)
		out += static_cast<char>(v >> (8 * bytes) & 0xff);
	return out;
}

static std::string box(const char *type, const std::string &content)
{
	return be(content.size() + 8) + type + content;
}

static std::uint64_t in_movie_time(std::uint64_t t, std::uint32_t timescale)
{
	return t * kMovieTimescale / timescale;
}

/* How many samples in a row have the same value, as "stts" and "ctts". */
template <typename F>
static std::string run_lengths(const std::vector<sample> &samples, F value)
{
	std::string out;
	std::uint32_t runs = 0;

	for (std::size_t i = 0; i < samples.size();) {
		const std::int64_t v = value(samples[i]);
		std::size_t end = i + 1;

		while (end < samples.size() && value(samples[end]) == v)
			end++;
		out += be(end - i) + be(static_cast<std::uint64_t>(v));
		runs++;
		i = end;
	}
	return be(runs) + out;
}

/* "data_at" is where the data of all chunks begins in the new file. */
static std::string make_tables(const track &t, std::uint64_t data_at)
{
	std::string sizes, sync, chunks, places, shifts;
	std::uint32_t syncs = 0, groups = 0;
	std::size_t before = 0;
	bool shifted = false;

	for (std::size_t i = 0; i < t.samples.size(); i++) {
		sizes += be(t.samples[i].size);
		shifted = shifted || t.samples[i].shift != 0;
		if (t.samples[i].sync) {
			sync += be(i + 1);
			syncs++;
		}
	}
	for (std::size_t i = 0; i < t.chunks.size(); i++) {
		places += be(data_at + t.chunks[i].out);
		if (t.chunks[i].samples != before) {
			before = t.chunks[i].samples;
			chunks += be(i + 1) + be(before) + be(1);
			groups++;
		}
	}
	/* Version 1 has signed shifts, which hold unsigned ones as well. */
	if (shifted)
		shifts = box("ctts", be(1, 1) + be(0, 3) +
			     run_lengths(t.samples, [](const sample &s) {
			return s.shift;
		}));

	return box("stbl", t.stsd +
		   box("stts", be(0) + run_lengths(t.samples,
						   [](const sample &s) {
			return static_cast<std::int64_t>(s.duration);
		   })) + shifts +
		   (syncs == t.samples.size() ? "" :
		    box("stss", be(0) + be(syncs) + sync)) +
		   box("stsc", be(0) + be(groups) + chunks) +
		   box("stsz", be(0) + be(0) + be(t.samples.size()) + sizes) +
		   box("stco", be(0) + be(t.chunks.size()) + places));
}

static std::string make_track(const track &t, std::uint32_t id,
			      std::uint64_t data_at)
{
	const std::uint64_t shown = in_movie_time(t.duration - t.skip,
						  t.timescale);

	return box("trak",
		   /* 3: enabled, and part of the film. */
		   box("tkhd", be(3) + be(0) + be(0) + be(id) + be(0) +
		       be(shown) + t.look) +
		   (t.skip == 0 ? "" :
		    box("edts", box("elst", be(0) + be(1) + be(shown) +
				    be(t.skip) + be(0x10000)))) +
		   box("mdia", box("mdhd", be(0) + be(0) + be(0) +
				   be(t.timescale) + be(t.duration) +
				   t.language) +
		       t.hdlr +
		       box("minf", t.header + t.dinf +
			   make_tables(t, data_at))));
}

static std::string make_moov(const track &picture, const track &sound,
			     std::uint64_t data_at)
{
	/* No turn, no scaling, full volume, and 3 is the next track's ID. */
	const std::string rest = be(0x10000) + be(0x100, 2) + std::string(10, '\0') +
		be(0x10000) + be(0) + be(0) + be(0) + be(0x10000) + be(0) +
		be(0) + be(0) + be(0x40000000) + std::string(24, '\0') + be(3);
	const std::uint64_t length = std::max(
		in_movie_time(picture.duration - picture.skip,
			      picture.timescale),
		in_movie_time(sound.duration - sound.skip, sound.timescale));

	return box("moov", box("mvhd", be(0) + be(0) + be(0) +
			       be(kMovieTimescale) + be(length) + rest) +
		   make_track(picture, 1, data_at) +
		   make_track(sound, 2, data_at));
}

/*
 * The chunks of both tracks in the order of their times, so that a player
 * finds picture and sound of a moment close to each other.
 */
static std::vector<std::pair<const input_file *, const chunk *>> interleave(
	const input_file &picture_file, track *picture,
	const input_file &sound_file, track *sound, std::uint64_t *size)
{
	std::vector<std::pair<const input_file *, const chunk *>> out;
	std::size_t p = 0, s = 0;

	*size = 0;
	while (p < picture->chunks.size() || s < sound->chunks.size()) {
		const bool is_picture = s == sound->chunks.size() ||
			(p < picture->chunks.size() &&
			 picture->chunks[p].time * sound->timescale <=
			 sound->chunks[s].time * picture->timescale);
		chunk &c = is_picture ? picture->chunks[p++] :
			sound->chunks[s++];

		c.out = *size;
		*size += c.size;
		out.emplace_back(is_picture ? &picture_file : &sound_file, &c);
	}
	return out;
}

static error write_all(const std::string &data, http_sink &out)
{
	return out.write(data.data(), data.size());
}

static error join(const input_file &picture_file, const input_file &sound_file,
		  http_sink &out)
{
	track picture = read_track(picture_file);
	track sound = read_track(sound_file);
	std::uint64_t size;

	if (picture.header.substr(4, 4) != "vmhd" ||
	    sound.header.substr(4, 4) != "smhd")
		throw malformed{ "it is not one with a picture and one with "
				 "sound" };

	const auto order = interleave(picture_file, &picture, sound_file,
				      &sound, &size);
	const std::string ftyp = box("ftyp", "isom" + be(0x200) +
				     "isomiso2mp41");
	/* The places have the same length whatever they are. */
	const std::uint64_t data_at = ftyp.size() +
		make_moov(picture, sound, 0).size() + 8;

	if ((data_at + size) >> 32)
		throw malformed{ "it is too large" };
	if (error e = write_all(ftyp + make_moov(picture, sound, data_at) +
				be(size + 8) + "mdat", out))
		return e;
	for (const auto &c : order) {
		static const std::uint64_t kPiece = 1u << 20;

		for (std::uint64_t at = 0; at < c.second->size;
		     at += kPiece) {
			const std::uint64_t n = std::min(kPiece,
							 c.second->size - at);

			if (error e = write_all(c.first->read(
							c.second->at + at, n),
						out))
				return e;
		}
	}
	return error();
}

error join_mp4(const std::string &picture, const std::string &sound,
	       http_sink &out)
{
	try {
		return join(input_file(picture), input_file(sound), out);
	} catch (const malformed &m) {
		return error(errc::layout_changed, "a video whose picture and "
			     "sound are apart cannot be joined: " +
			     std::string(m.what));
	}
}

} /* namespace libsocial */
