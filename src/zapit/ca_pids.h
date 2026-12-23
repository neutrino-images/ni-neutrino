/*
 * ca_pids.h - the PIDs a CI module needs besides those of the picture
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
 *
 * With a tuner of this box the module gets the whole transponder. A tuner of
 * another box sends only the PIDs asked for, and what the demuxes filter
 * names neither the ECMs (which carry the keys) nor the CAT and the EMMs
 * (which carry the subscription): the module then descrambles nothing.
 */

#ifndef __zapit_ca_pids_h__
#define __zapit_ca_pids_h__

#include <inttypes.h>
#include <stddef.h>

#include <map>
#include <set>
#include <vector>

namespace ca_pids
{

typedef std::set<uint16_t> Pids;
typedef std::set<uint16_t> CaIds;

const uint16_t CAT_PID = 1;

/* the ECM PIDs in a PMT section (table id to CRC) for these CA systems */
Pids ecmPids(const uint8_t *pmt, size_t len, const CaIds &caids);

/* the EMM PIDs out of the CAT, read from a transport stream */
class CatReader
{
	public:
		explicit CatReader(const CaIds &ids) : caids(ids), version(-1), collecting(false), counter(0) {}
		/* whole TS packets of any PIDs; true when pids() changed */
		bool feed(const uint8_t *ts, size_t len);
		const Pids &pids() const { return found; }

	private:
		bool section(const uint8_t *s, size_t len);

		CaIds caids;
		int version;
		std::map<int, Pids> sections; /* of this version, by number */
		Pids found;
		std::vector<uint8_t> buf;
		bool collecting;
		int counter;
};

} // namespace ca_pids

#endif
