/*
 * ca_pids.cpp - the PIDs a CI module needs besides those of the picture
 *
 * Copyright (C) 2026 TangoCash
 *
 * License: GPL-2.0-or-later
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include <zapit/ca_pids.h>

namespace ca_pids
{

namespace
{

const uint8_t CA_DESCRIPTOR = 0x09;

void caDescriptors(const uint8_t *d, size_t len, const CaIds &caids, Pids &out)
{
	while (len >= 2) {
		size_t l = d[1];
		if (l + 2 > len)
			return;
		if (d[0] == CA_DESCRIPTOR && l >= 4) {
			uint16_t caid = d[2] << 8 | d[3];
			uint16_t pid = (d[4] & 0x1f) << 8 | d[5];
			/* 0x1fff: the system is named, without a stream */
			if (caids.count(caid) && pid > CAT_PID && pid < 0x1fff)
				out.insert(pid);
		}
		d += l + 2;
		len -= l + 2;
	}
}

/* 0 over a whole section with its CRC */
uint32_t crc32(const uint8_t *d, size_t len)
{
	uint32_t crc = 0xffffffff;
	while (len--) {
		crc ^= (uint32_t)*d++ << 24;
		for (int i = 0; i < 8; i++)
			crc = crc & 0x80000000 ? crc << 1 ^ 0x04c11db7 : crc << 1;
	}
	return crc;
}

} // namespace

Pids ecmPids(const uint8_t *pmt, size_t len, const CaIds &caids)
{
	Pids out;
	if (!pmt || len < 16 || pmt[0] != 0x02)
		return out;
	size_t end = ((pmt[1] & 0x0f) << 8 | pmt[2]) + 3;
	if (end < 16 || end > len)
		return out;
	end -= 4; /* CRC */
	size_t l = (pmt[10] & 0x0f) << 8 | pmt[11];
	size_t at = 12;
	if (at + l > end)
		return out;
	caDescriptors(pmt + at, l, caids, out);
	at += l;
	while (at + 5 <= end) {
		l = (pmt[at + 3] & 0x0f) << 8 | pmt[at + 4];
		at += 5;
		if (at + l > end)
			break;
		caDescriptors(pmt + at, l, caids, out);
		at += l;
	}
	return out;
}

bool CatReader::section(const uint8_t *s, size_t len)
{
	/* the next one (current_next_indicator 0) is not in force yet */
	if (len < 12 || s[0] != 0x01 || !(s[5] & 1) || crc32(s, len) != 0)
		return false;
	int v = s[5] >> 1 & 0x1f;
	if (v != version) {
		version = v;
		sections.clear();
	}
	if (sections.count(s[6]))
		return false;
	Pids &p = sections[s[6]];
	caDescriptors(s + 8, len - 12, caids, p);
	/* kept from the last version until all of this one is there */
	if (sections.size() <= s[7])
		return false;
	Pids all;
	for (std::map<int, Pids>::iterator it = sections.begin(); it != sections.end(); ++it)
		all.insert(it->second.begin(), it->second.end());
	if (all == found)
		return false;
	found = all;
	return true;
}

bool CatReader::feed(const uint8_t *ts, size_t len)
{
	bool changed = false;
	for (; len >= 188; ts += 188, len -= 188) {
		if (ts[0] != 0x47 || (ts[1] & 0x1f) != 0 || ts[2] != CAT_PID || ts[1] & 0x80 || ts[3] & 0xc0 || !(ts[3] & 0x10))
			continue;
		size_t at = 4;
		if (ts[3] & 0x20)
			at += 1 + ts[4];
		if (at >= 188)
			continue;
		int cc = ts[3] & 0x0f;
		if (ts[1] & 0x40) {
			/* the sections end in this packet before the pointer's target */
			size_t start = at + 1 + ts[at];
			if (start >= 188) {
				collecting = false;
				continue;
			}
			if (collecting && cc == ((counter + 1) & 0x0f))
				buf.insert(buf.end(), ts + at + 1, ts + start);
			else
				buf.clear();
			if (buf.size() >= 3) {
				size_t l = ((buf[1] & 0x0f) << 8 | buf[2]) + 3;
				if (buf.size() >= l)
					changed |= section(&buf[0], l);
			}
			buf.assign(ts + start, ts + 188);
			collecting = true;
		} else {
			if (!collecting)
				continue;
			if (cc != ((counter + 1) & 0x0f)) {
				collecting = false;
				continue;
			}
			buf.insert(buf.end(), ts + at, ts + 188);
		}
		counter = cc;
		while (buf.size() >= 3 && buf[0] != 0xff) {
			size_t l = ((buf[1] & 0x0f) << 8 | buf[2]) + 3;
			if (buf.size() < l)
				break;
			changed |= section(&buf[0], l);
			buf.erase(buf.begin(), buf.begin() + l);
		}
		if (!buf.empty() && buf[0] == 0xff) {
			buf.clear();
			collecting = false;
		}
	}
	return changed;
}

} // namespace ca_pids
