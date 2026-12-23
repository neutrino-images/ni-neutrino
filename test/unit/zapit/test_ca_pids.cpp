/*
 * test_ca_pids.cpp - the PIDs a CI module needs of a remote tuner
 *
 * Copyright (C) 2026 TangoCash
 *
 * License: GPL-2.0-or-later
 *
 * ca_pids reads the ECM PIDs out of a PMT and the EMM PIDs out of the CAT.
 * These cases drive the shipped object.
 */

#include "support/catch.hpp"

#include <zapit/ca_pids.h>

#include <algorithm>

using ca_pids::CaIds;
using ca_pids::CatReader;
using ca_pids::Pids;

namespace
{

typedef std::vector<uint8_t> Bytes;

void add(Bytes &to, const Bytes &b)
{
	to.insert(to.end(), b.begin(), b.end());
}

Bytes ca(uint16_t caid, uint16_t pid)
{
	return { 0x09, 4, (uint8_t)(caid >> 8), (uint8_t)caid, (uint8_t)(0xe0 | pid >> 8), (uint8_t)pid };
}

/* length and CRC of a section */
Bytes closed(Bytes s)
{
	size_t l = s.size() - 3 + 4;
	s[1] = 0xb0 | l >> 8;
	s[2] = l;
	uint32_t crc = 0xffffffff;
	for (size_t i = 0; i < s.size(); i++)
		for (int b = 7; b >= 0; b--)
			crc = (crc << 1) ^ (((crc >> 31) ^ (s[i] >> b & 1)) ? 0x04c11db7 : 0);
	for (int i = 24; i >= 0; i -= 8)
		s.push_back(crc >> i);
	return s;
}

Bytes cat(int version, int number, int last, const Bytes &descriptors)
{
	Bytes s = { 0x01, 0, 0, 0xff, 0xff, (uint8_t)(0xc1 | version << 1), (uint8_t)number, (uint8_t)last };
	add(s, descriptors);
	return closed(s);
}

Bytes packets(const Bytes &section, int cc, uint16_t pid = 1)
{
	Bytes out, data(1, 0);
	add(data, section);
	for (size_t at = 0; at < data.size(); at += 184, cc++) {
		Bytes p = { 0x47, (uint8_t)((at ? 0 : 0x40) | pid >> 8), (uint8_t)pid, (uint8_t)(0x10 | (cc & 0xf)) };
		p.insert(p.end(), data.begin() + at, data.begin() + std::min(at + 184, data.size()));
		p.resize(188, 0xff);
		add(out, p);
	}
	return out;
}

const CaIds kModule = { 0x1811, 0x1843, 0x1860, 0x186a };

} // namespace

TEST_CASE("P1: the ECM PIDs of the module's systems, of the programme and of its streams", "[zapit][ca_pids]")
{
	Bytes programme = ca(0x1830, 0x1ccc), stream = ca(0x186a, 0x1fcc);
	add(programme, ca(0x1843, 0x19cc));
	add(stream, ca(0x1860, 0x1fff));
	Bytes s = { 0x02, 0, 0, 0xef, 0x10, 0xc1, 0, 0, 0xe0, 0xff, 0xf0, (uint8_t)programme.size() };
	add(s, programme);
	add(s, { 0x1b, 0xe0, 0xff, 0xf0, (uint8_t)stream.size() });
	add(s, stream);
	add(s, { 0x03, 0xe1, 0x03, 0xf0, 0 });
	s = closed(s);
	REQUIRE(ca_pids::ecmPids(&s[0], s.size(), kModule) == Pids({ 0x19cc, 0x1fcc }));
	REQUIRE(ca_pids::ecmPids(&s[0], s.size(), CaIds()).empty());
	/* cut short anywhere: nothing read past the end */
	for (size_t n = 0; n < s.size(); n++) {
		Bytes cut(s.begin(), s.begin() + n);
		REQUIRE(ca_pids::ecmPids(cut.data(), cut.size(), kModule).empty());
	}
	REQUIRE(ca_pids::ecmPids(NULL, 0, kModule).empty());
}

TEST_CASE("P2: the EMM PIDs of the CAT, told once", "[zapit][ca_pids]")
{
	Bytes d = ca(0x1843, 0x1b0);
	add(d, ca(0x0500, 0x1b1));
	CatReader r(kModule);
	Bytes ts = packets(cat(3, 0, 0, d), 5, 0x100);
	REQUIRE_FALSE(r.feed(&ts[0], ts.size())); /* another PID */
	ts = packets(cat(3, 0, 0, d), 5);
	REQUIRE(r.feed(&ts[0], ts.size()));
	REQUIRE(r.pids() == Pids({ 0x1b0 }));
	REQUIRE_FALSE(r.feed(&ts[0], ts.size()));
	ts = packets(cat(4, 0, 0, ca(0x1860, 0x1b2)), 6);
	REQUIRE(r.feed(&ts[0], ts.size()));
	REQUIRE(r.pids() == Pids({ 0x1b2 }));
}

TEST_CASE("P3: a CAT over several packets and sections", "[zapit][ca_pids]")
{
	Bytes d;
	for (int i = 0; i < 60; i++)
		add(d, ca(0x0500, 0x200 + i));
	add(d, ca(0x1843, 0x1b0));
	CatReader r(kModule);
	Bytes ts = packets(cat(1, 0, 1, d), 14);
	REQUIRE(ts.size() == 3 * 188);
	/* packet by packet, as it comes off the network */
	for (size_t at = 0; at < ts.size(); at += 188)
		REQUIRE_FALSE(r.feed(&ts[at], 188));
	ts = packets(cat(1, 1, 1, ca(0x186a, 0x1b3)), 1);
	REQUIRE(r.feed(&ts[0], ts.size()));
	REQUIRE(r.pids() == Pids({ 0x1b0, 0x1b3 }));
}

TEST_CASE("P4: a damaged CAT, one with a lost packet and the next one are not taken", "[zapit][ca_pids]")
{
	CatReader r(kModule);
	Bytes s = cat(1, 0, 0, ca(0x1843, 0x1b0));
	s[13] ^= 1;
	Bytes ts = packets(s, 0);
	REQUIRE_FALSE(r.feed(&ts[0], ts.size()));
	Bytes d;
	for (int i = 0; i < 60; i++)
		add(d, ca(0x1843, 0x200 + i));
	ts = packets(cat(1, 0, 0, d), 0);
	ts.erase(ts.begin() + 188, ts.begin() + 376);
	REQUIRE_FALSE(r.feed(&ts[0], ts.size()));
	s = cat(1, 0, 0, ca(0x1843, 0x1b0));
	s.resize(s.size() - 4);
	s[5] &= 0xfe;
	ts = packets(closed(s), 0);
	REQUIRE_FALSE(r.feed(&ts[0], ts.size()));
	REQUIRE(r.pids().empty());
}
