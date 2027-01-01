/*
 * tunershare.h - lend tuners to other receivers in the LAN and use theirs
 *
 * Copyright (C) 2026 TangoCash
 *
 * License: GPLv2
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation;
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 *
 * The wire protocol ("tunershare", version 1) is shared with other receivers
 * that speak it, so boxes of different kinds share their tuners:
 *
 * Heartbeat: UDP broadcast to port 8095 every 5 s (and at once on a
 * change), one JSON object:
 *   {"evo":"tunershare","v":1,"id","name","model","version","api","stream",
 *    "share","tuners":[{"tuner","name","types","satellites","free"}]}
 * A box is gone when three heartbeats did not come. Only from private IPv4
 * addresses (LAN): 10/8, 172.16/12, 192.168/16, 169.254/16; the address is
 * the packet's source, not what it says.
 *
 * TCP (stream port 8096), one command line, the answer "OK [json]" or
 * "ERR json" ({"error","message"}):
 *   PAIR {"id","name"}            the other box shows a PIN on its TV
 *   PIN {"id","name","pin"}       OK {"token","name"}: the credential
 *   STREAM {"lease","key"}        OK, then TS; this side sends
 *                                 "PIDS <pid> <pid> ..." lines
 * The lease comes from POST /api/tunershare/lease on the other box's "api"
 * port with that token (Bearer), body {"from","name","tuner","tp"}, answer
 * {"lease","key","tuner","stream"}. Here the stream port answers that HTTP
 * request too and is announced as "api".
 *
 * Tuners of this box: only independent ones that are offered, not locked
 * and not the live tuner (in standby and during its EPG scan any) are lent;
 * the box takes a lent one back as soon as it needs it itself
 * (CFEManager::allocateFE).
 *
 * Tuners of other boxes: only when no own tuner can receive a channel or
 * all are busy. The TS goes into a virtual frontend of the STB driver
 * (/dev/misc/vtunerN, the way enigma2 attaches USB tuners); its demuxes
 * tell which PIDs to ask for (MSG_PIDLIST); those a CI module needs besides
 * (ECM, CAT, EMM) are asked for by setCaPids().
 */

#ifndef __zapit_tunershare_h__
#define __zapit_tunershare_h__

#include <inttypes.h>
#include <map>
#include <string>
#include <vector>

#include "ca_pids.h"
#include "frontend_types.h"

class CFrontend;
class CZapitChannel;
struct TunerShareImpl;

class CTunerShare
{
	public:
		/* the versions of the wire format this box speaks ("v" and
		   "vmin" of the heartbeat) */
		static const int PROTOCOL = 1;
		static const int PROTOCOL_MIN = 1;
		struct Tuner {
			int number;
			std::string name;
			std::vector<std::string> types;
			std::vector<int> satellites;
			bool free;
		};
		struct Box {
			std::string id, name, model, version, address;
			std::string system; // the software it runs ("neutrino", "evo"), empty when unknown
			std::string running; // offline, but its address is online with another id: that one's system
			bool online;     // heard within the last 15 s
			bool share;      // it lends tuners
			bool paired;     // this box holds its credential
			bool client;     // it holds one of this box: may use its tuners
			bool use;        // its tuners may be used here
			bool compatible; // the two share a protocol version; if not: listed, not used
			bool update_self; // not compatible, and this box is the older one
			std::vector<Tuner> tuners;
		};
		struct Client {
			std::string id, name, address;
			std::string system; // as in Box; empty: not heard since pairing
			bool online;     // heard within the last 15 s
			std::vector<int> tuners; // those of this box it holds at the moment
		};
		struct Remote {
			std::string key;  // "<box id>/<tuner>"
			std::string box_name;
			int frontend;     // the virtual frontend's number
			bool active;      // TS arrives
		};

		static CTunerShare *getInstance();

		void Start();
		void Stop();

		/* settings */
		bool getShare();
		void setShare(bool on);
		bool getUse();
		void setUse(bool on);
		std::string getName();
		void setName(const std::string &name);
		bool getOffered(int fe_number);
		void setOffered(int fe_number, bool on);
		/* a box that lends its tuners but never uses others' (Coolstream,
		   MIPS): no virtual tuners there, or none known to work */
		static bool lendOnly();
		/* are there virtual tuners for the tuners of others */
		bool haveVTuners();

		/* other boxes */
		std::vector<Box> getBoxes();
		/* PAIR: the other box shows a PIN; false + message on refusal */
		bool requestPairing(const std::string &box_id, std::string &error);
		/* PIN: false + message on refusal */
		bool completePairing(const std::string &box_id, const std::string &pin, std::string &error);
		void unpair(const std::string &box_id);
		void setBoxUse(const std::string &box_id, bool on);

		/* boxes that paired with this one */
		std::vector<Client> getClients();
		void revokeClient(const std::string &client_id);

		/* the remote tuners in use here */
		std::vector<Remote> getRemotes();

		/* zapit's side, under the CFEManager mutex */
		bool isLent(CFrontend *fe);
		/* ends the lease on an own tuner; it is free when this returns */
		void reclaim(CFrontend *fe);
		/* a remote tuner for the channel when no own one can take it:
		   NULL when none; the frontend is tuned by setParameters (tune) */
		CFrontend *allocateRemote(CZapitChannel *channel, CFrontend *livefe, bool forrecord);
		bool canTuneRemote(CZapitChannel *channel);
		/* the remote tuner on that transponder, NULL when none */
		CFrontend *remoteFor(uint64_t transponder_id);
		/* remote tuners nothing here holds any more: freed on their box */
		void releaseUnused(CFrontend *livefe);
		/* what the CI modules descramble now: their CA systems and the ECM
		   PIDs of the channels by transponder. The whole of it each time;
		   remote tuners on these transponders are asked for them as well */
		typedef std::map<uint64_t, ca_pids::Pids> CaPids;
		void setCaPids(const ca_pids::CaIds &caids, const CaPids &ecm);
		/* the heartbeat says at once what changed (zap, lock) */
		void changed();

		/* CFrontend's side for a remote frontend */
		bool tune(CFrontend *fe, const FrontendParameters &feparams, int32_t satellite_position,
			  uint16_t onid, uint16_t tsid);
		bool remoteActive(CFrontend *fe);
		std::string remoteBoxName(CFrontend *fe);

	private:
		CTunerShare();
		~CTunerShare();
		TunerShareImpl *d;
};

#endif
