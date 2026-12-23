// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
 *
 * Files are built here box by box. That players accept the result was
 * checked with ffmpeg on real ones: it decodes them, and finds the same
 * packets at the same times as in the files they were made of.
 */
#include <libsocial/media/mp4_join.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>

using namespace libsocial;
namespace fs = std::filesystem;

static std::string be(std::uint64_t v, int n = 4)
{
	std::string out;

	while (n-- > 0)
		out += static_cast<char>(v >> (8 * n) & 0xff);
	return out;
}

static std::string box(const std::string &type, const std::string &content)
{
	return be(content.size() + 8) + type + content;
}

static std::uint32_t u32(const std::string &s, std::size_t at)
{
	std::uint32_t v = 0;

	for (std::size_t i = 0; i < 4; i++)
		v = v << 8 | static_cast<unsigned char>(s.at(at + i));
	return v;
}

/* The content of the n-th box of a type, wherever it is nested. */
static std::string find(const std::string &file, const std::string &type,
			int n = 0)
{
	std::size_t at = 0;

	while (n-- >= 0) {
		at = file.find(type, at + 4);
		if (at == std::string::npos)
			return "";
	}
	return file.substr(at + 4, u32(file, at - 4) - 8);
}

namespace {

/* A file in fragments, with what the tests change about it. */
struct source {
	bool			picture = true;
	std::uint32_t		timescale = 1000;
	std::uint32_t		skip = 0;
	std::uint32_t		id = 1;
	std::uint32_t		fragment_id = 1;
	std::uint32_t		first_time = 0;
	std::string		shifts;		/* of each sample, 4 bytes */
	std::vector<std::vector<std::string>> fragments;

	std::string str(void) const
	{
		const std::string tkhd = be(3) + be(1) + be(2) + be(id) +
			be(0) + be(0) + std::string(52, 'L') + be(1080 << 16) +
			be(1920 << 16);
		const std::string edit = skip == 0 ? "" :
			box("edts", box("elst", be(0) + be(1) + be(0) +
					be(skip) + be(0x10000)));
		std::string out = box("ftyp", "isom" + be(0)) +
			box("moov", box("mvhd", std::string(100, '\0')) +
			    box("trak", box("tkhd", tkhd) + edit +
				box("mdia", box("mdhd", be(0) + be(1) + be(2) +
						be(timescale) + be(0) +
						be(0x55c40000)) +
				    box("hdlr", picture ? "vide" : "soun") +
				    box("minf", box("dinf", "D") +
					box("stbl", box("stsd", "codec")) +
					box(picture ? "vmhd" : "smhd",
					    "H")))) +
			    box("mvex", box("trex", be(0) + be(id) + be(1) +
					    be(100) + be(0) + be(0x10000))));
		std::uint32_t time = first_time;
		std::size_t n = 0;

		for (const auto &samples : fragments) {
			/* Offset, first sample's flags, sizes, shifts. */
			std::string run = be(shifts.empty() ? 0x205 : 0xa05) +
				be(samples.size()) + "OFFS" + be(0);
			std::string data;

			for (const std::string &s : samples) {
				run += be(s.size());
				if (!shifts.empty())
					run += shifts.substr(4 * n, 4);
				data += s;
				n++;
			}

			std::string moof = box("moof", box("mfhd", be(0) +
							   be(1)) +
				box("traf", box("tfhd", be(0x20000) +
						be(fragment_id)) +
				    box("tfdt", be(0) + be(time)) +
				    box("trun", run)));

			moof.replace(moof.find("OFFS"), 4,
				     be(moof.size() + 8));
			out += moof + box("mdat", data);
			time += static_cast<std::uint32_t>(samples.size()) *
				100;
		}
		return out;
	}
};

struct string_sink : http_sink {
	error write(const char *data, std::size_t n) override
	{
		to.append(data, n);
		return full ? error(errc::io_failed, "full") : error();
	}

	std::string	to;
	bool		full = false;
};

class mp4_test : public testing::Test {
protected:
	void SetUp(void) override
	{
		std::string t = (fs::temp_directory_path() /
				 "libsocial-mp4-XXXXXX").string();

		ASSERT_NE(mkdtemp(t.data()), nullptr);
		dir = t;
		picture.fragments = {{ "P1", "p2", "p3" }, { "P4", "p5" }};
		sound.picture = false;
		sound.fragments = {{ "s1", "s2" }, { "s3" }, { "s4", "s5" }};
	}

	void TearDown(void) override { fs::remove_all(dir); }

	error join(const std::string &p, const std::string &s)
	{
		std::ofstream(dir / "p", std::ios::binary) << p;
		std::ofstream(dir / "s", std::ios::binary) << s;
		out.to.clear();
		return join_mp4(dir / "p", dir / "s", out);
	}

	fs::path	dir;
	source		picture, sound;
	string_sink	out;
};

} /* namespace */

TEST_F(mp4_test, puts_the_tracks_side_by_side)
{
	const error e = join(picture.str(), sound.str());

	ASSERT_FALSE(e) << e.message();
	EXPECT_EQ(find(out.to, "moof"), "");
	EXPECT_EQ(find(out.to, "mvex"), "");
	/* By time: 0-300, 0-200, 200-300, 300-500, 300-500. */
	EXPECT_EQ(find(out.to, "mdat"), "P1p2p3s1s2s3P4p5s4s5");
	EXPECT_EQ(find(out.to, "hdlr", 0), "vide");
	EXPECT_EQ(find(out.to, "hdlr", 1), "soun");
	EXPECT_EQ(find(out.to, "stsd", 0), "codec");
	EXPECT_EQ(u32(find(out.to, "tkhd", 0), 12), 1u);
	EXPECT_EQ(u32(find(out.to, "tkhd", 1), 12), 2u) << "IDs differ";
	EXPECT_EQ(u32(find(out.to, "tkhd", 0), 76), 1080u << 16);
	EXPECT_EQ(u32(find(out.to, "mvhd"), 16), 500u);
}

TEST_F(mp4_test, says_where_every_sample_is)
{
	ASSERT_FALSE(join(picture.str(), sound.str()));

	const std::size_t data = out.to.find("mdat") + 4;
	const std::string places = find(out.to, "stco", 0);
	const std::string sound_places = find(out.to, "stco", 1);

	ASSERT_EQ(u32(places, 4), 2u);
	EXPECT_EQ(u32(places, 8), data);
	EXPECT_EQ(out.to.substr(u32(places, 12), 4), "P4p5");
	ASSERT_EQ(u32(sound_places, 4), 3u);
	EXPECT_EQ(out.to.substr(u32(sound_places, 12), 2), "s3");
	EXPECT_EQ(find(out.to, "stsc", 0),
		  be(0) + be(2) + be(1) + be(3) + be(1) + be(2) + be(2) + be(1));
	EXPECT_EQ(find(out.to, "stsz", 0), be(0) + be(0) + be(5) + be(2) +
		  be(2) + be(2) + be(2) + be(2));
	EXPECT_EQ(find(out.to, "stts", 0), be(0) + be(1) + be(5) + be(100));
	EXPECT_EQ(find(out.to, "stss", 0), be(0) + be(2) + be(1) + be(4))
		<< "the first of each fragment";
	EXPECT_EQ(find(out.to, "ctts"), "");
	EXPECT_EQ(find(out.to, "edts"), "");
}

TEST_F(mp4_test, keeps_what_comes_before_the_beginning)
{
	sound.timescale = 500;
	sound.skip = 50;
	ASSERT_FALSE(join(picture.str(), sound.str()));
	/* (500 - 50) / 500 s, in thousandths. */
	EXPECT_EQ(find(out.to, "elst"),
		  be(0) + be(1) + be(900) + be(50) + be(0x10000));
	EXPECT_EQ(u32(find(out.to, "mvhd"), 16), 900u);
}

TEST_F(mp4_test, keeps_the_order_in_which_pictures_are_shown)
{
	picture.shifts = be(100) + be(200) + be(200) + be(0) + be(0);
	ASSERT_FALSE(join(picture.str(), sound.str()));
	EXPECT_EQ(find(out.to, "ctts"), be(0x01000000) + be(3) + be(1) +
		  be(100) + be(2) + be(200) + be(2) + be(0));
}

TEST_F(mp4_test, refuses_what_it_does_not_understand)
{
	source s;

	EXPECT_EQ(join(sound.str(), sound.str()).code(), errc::layout_changed);
	EXPECT_EQ(join(picture.str(), picture.str()).code(),
		  errc::layout_changed);
	EXPECT_EQ(join("", sound.str()).code(), errc::layout_changed);
	EXPECT_EQ(join("<!DOCTYPE html>", sound.str()).code(),
		  errc::layout_changed);
	s = picture;
	s.fragment_id = 2;
	EXPECT_EQ(join(s.str(), sound.str()).code(), errc::layout_changed);
	s = picture;
	s.first_time = 100;
	EXPECT_EQ(join(s.str(), sound.str()).code(), errc::layout_changed);
	s = picture;
	s.timescale = 0;
	EXPECT_EQ(join(s.str(), sound.str()).code(), errc::layout_changed);
	s = sound;
	s.skip = 500;
	EXPECT_EQ(join(picture.str(), s.str()).code(), errc::layout_changed);
	EXPECT_EQ(join_mp4(dir / "nowhere", dir / "s", out).code(),
		  errc::layout_changed);
}

TEST_F(mp4_test, survives_files_cut_off_or_changed)
{
	const std::string whole = picture.str(), s = sound.str();

	for (std::size_t n = 0; n < whole.size(); n++)
		EXPECT_TRUE(join(whole.substr(0, n), s) ||
			    whole.compare(n + 4, 4, "moof") == 0 ||
			    n == whole.rfind("moof") - 4) << n;
	for (std::size_t n = 0; n < whole.size(); n++) {
		for (int bit : { 0, 7 }) {
			std::string odd = whole;

			odd[n] = static_cast<char>(odd[n] ^ (1 << bit));
			join(odd, s);
			join(s, odd);
		}
	}
}

TEST_F(mp4_test, stops_when_the_file_cannot_be_written)
{
	out.full = true;
	EXPECT_EQ(join(picture.str(), sound.str()).code(), errc::io_failed);
}
