/*
 * tunershare.cpp - lend tuners to other receivers in the LAN and use theirs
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
 * The protocol is described in tunershare.h. Lock order: the CFEManager
 * mutex before this module's one (m); neither is held while talking to
 * another box, except where noted.
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <zapit/tunershare.h>
#include <zapit/femanager.h>
#include <zapit/frontend_c.h>
#include <zapit/channel.h>
#include <zapit/getservices.h>
#include <zapit/settings.h>
#include <zapit/zapit.h>
#include <zapit/client/zapitclient.h>
#include <zapit/debug.h>

#include <system/httptool.h>
#include <system/helpers-json.h>
#include <system/localize.h>
#include <system/set_threadname.h>
#include <driver/rcinput.h>
#include <neutrinoMessages.h>

#include <dmx_hal.h>
#include <hardware_caps.h>

#include <arpa/inet.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include <linux/dvb/frontend.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>

extern CLocaleManager *g_Locale;
extern CRCInput *g_RCInput;

#define TS_CONFIG_FILE CONFIGDIR "/tunershare.json"

namespace
{

const int HEARTBEAT_PORT = 8095;
const int STREAM_PORT = 8096;
const int HEARTBEAT_SECONDS = 5;
/* the versions of the wire format this box speaks: v is raised only for a
   change older boxes cannot follow, vmin when the code for an old version
   goes; additions (optional fields, features, commands) raise neither */
const int PROTOCOL = CTunerShare::PROTOCOL;
const int PROTOCOL_MIN = CTunerShare::PROTOCOL_MIN;
const int GONE_SECONDS = 3 * HEARTBEAT_SECONDS;
/* a lease nobody took up with STREAM */
const int LEASE_CLAIM_SECONDS = 10;
/* a remote tuner that failed or was taken back is not tried again for this long */
const int LOST_SECONDS = 30;
/* a remote tuner allocated but not yet locked or live: kept for this long */
const int GRACE_SECONDS = 10;
const int MAX_CONNECTIONS = 16;
/* live TV without a tuner after a take-back: zapped again this often */
const int LIVE_RETRY_SECONDS = 5;
const int MAX_VTUNERS = 16;

typedef std::chrono::steady_clock Clock;

int secondsSince(Clock::time_point t)
{
	return (int)std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - t).count();
}

/* ------------------------------------------------------------ helpers */

bool privateIPv4(uint32_t a)
{
	return (a >> 24) == 10 || (a >> 20) == (172u << 4 | 1) || (a >> 16) == (192u << 8 | 168) ||
	       (a >> 16) == (169u << 8 | 254);
}

std::string ipText(uint32_t a)
{
	char b[INET_ADDRSTRLEN];
	struct in_addr in;
	in.s_addr = htonl(a);
	inet_ntop(AF_INET, &in, b, sizeof(b));
	return b;
}

std::string randomHex(size_t bytes)
{
	std::string out;
	unsigned char buf[64];
	if (bytes > sizeof(buf))
		bytes = sizeof(buf);
	int fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
	ssize_t n = fd >= 0 ? read(fd, buf, bytes) : -1;
	if (fd >= 0)
		close(fd);
	if (n != (ssize_t)bytes) {
		/* never on a box; still not a constant */
		srandom((unsigned)time(NULL) ^ (unsigned)getpid());
		for (size_t i = 0; i < bytes; i++)
			buf[i] = (unsigned char)random();
	}
	static const char hex[] = "0123456789abcdef";
	for (size_t i = 0; i < bytes; i++) {
		out += hex[buf[i] >> 4];
		out += hex[buf[i] & 15];
	}
	return out;
}

bool sameSecret(const std::string &a, const std::string &b)
{
	if (a.size() != b.size() || a.empty())
		return false;
	unsigned char diff = 0;
	for (size_t i = 0; i < a.size(); i++)
		diff |= (unsigned char)(a[i] ^ b[i]);
	return diff == 0;
}

std::string compactJson(const Json::Value &v)
{
	Json::FastWriter w;
	std::string s = w.write(v);
	while (!s.empty() && (s[s.size() - 1] == '\n' || s[s.size() - 1] == '\r'))
		s.erase(s.size() - 1);
	return s;
}

bool parseJson(const std::string &text, Json::Value &out)
{
	std::string t = text, err;
	return parseJsonFromString(t, &out, &err);
}

int connectTo(const std::string &host, int port, int timeout_ms, std::string &error)
{
	struct sockaddr_in sa;
	memset(&sa, 0, sizeof(sa));
	sa.sin_family = AF_INET;
	sa.sin_port = htons(port);
	if (inet_pton(AF_INET, host.c_str(), &sa.sin_addr) != 1) {
		error = "bad address " + host;
		return -1;
	}
	int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
	if (fd < 0) {
		error = strerror(errno);
		return -1;
	}
	int r = connect(fd, (struct sockaddr *)&sa, sizeof(sa));
	if (r < 0 && errno == EINPROGRESS) {
		struct pollfd p = { fd, POLLOUT, 0 };
		r = poll(&p, 1, timeout_ms);
		int e = 0;
		socklen_t el = sizeof(e);
		if (r == 1 && getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &el) == 0 && e == 0)
			r = 0;
		else {
			error = r == 0 ? std::string("timeout") : std::string(strerror(e ? e : errno));
			r = -1;
		}
	} else if (r < 0)
		error = strerror(errno);
	if (r < 0) {
		close(fd);
		return -1;
	}
	int flags = fcntl(fd, F_GETFL);
	fcntl(fd, F_SETFL, flags & ~O_NONBLOCK);
	struct timeval tv = { 5, 0 };
	setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
	return fd;
}

bool sendAll(int fd, const char *data, size_t len)
{
	while (len > 0) {
		ssize_t n = send(fd, data, len, MSG_NOSIGNAL);
		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0)
			return false;
		data += n;
		len -= (size_t)n;
	}
	return true;
}

bool sendAll(int fd, const std::string &s)
{
	return sendAll(fd, s.data(), s.size());
}

/* one line (without "\n"), at most 64 KB; false on timeout or EOF. buf keeps
   what came after it */
bool readLine(int fd, std::string &buf, std::string &line, int timeout_ms)
{
	Clock::time_point start = Clock::now();
	for (;;) {
		size_t nl = buf.find('\n');
		if (nl != std::string::npos) {
			line = buf.substr(0, nl);
			if (!line.empty() && line[line.size() - 1] == '\r')
				line.erase(line.size() - 1);
			buf.erase(0, nl + 1);
			return true;
		}
		if (buf.size() > 65536)
			return false;
		int left = timeout_ms - (int)std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
		if (left <= 0)
			return false;
		struct pollfd p = { fd, POLLIN, 0 };
		int r = poll(&p, 1, left);
		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return false;
		char b[4096];
		ssize_t n = recv(fd, b, sizeof(b), 0);
		if (n <= 0)
			return false;
		buf.append(b, (size_t)n);
	}
}

std::string errLine(const std::string &code, const std::string &message)
{
	Json::Value e;
	e["error"] = code;
	e["message"] = message;
	return "ERR " + compactJson(e) + "\n";
}

/* one command and its answer line: "OK ..." -> true with the JSON (or null)
   in answer; "ERR ..." -> false with its message in error */
bool request(const std::string &host, int port, const std::string &line, Json::Value &answer, std::string &error,
	     int timeout_ms = 10000)
{
	int fd = connectTo(host, port, 3000, error);
	if (fd < 0)
		return false;
	std::string buf, reply;
	bool ok = sendAll(fd, line + "\n") && readLine(fd, buf, reply, timeout_ms);
	close(fd);
	if (!ok) {
		error = "no answer";
		return false;
	}
	answer = Json::Value();
	if (reply.compare(0, 2, "OK") == 0) {
		if (reply.size() > 3)
			parseJson(reply.substr(3), answer);
		return true;
	}
	Json::Value e;
	if (reply.compare(0, 3, "ERR") == 0 && reply.size() > 4 && parseJson(reply.substr(4), e) && e.isObject())
		error = e.get("message", e.get("error", "refused").asString()).asString();
	else
		error = "unexpected answer";
	return false;
}

/* a text with "%s" for the box: the locale's, or the English one where
   the locale files on the box do not know it yet (they answer the key) */
const char *loc(neutrino_locale_t l, const char *fallback)
{
	const char *t = g_Locale ? g_Locale->getText(l) : NULL;
	return t && strstr(t, "%s") ? t : fallback;
}

/* shown on the TV, the text copied for the receiver */
void showOnTv(neutrino_msg_t msg, const std::string &text, int timeout)
{
	if (!g_RCInput)
		return;
	std::string t = text;
	if (timeout > 0)
		t += "&timeout=" + std::to_string(timeout);
	unsigned char *data = new unsigned char[t.size() + 1];
	memcpy(data, t.c_str(), t.size() + 1);
	if (!g_RCInput->postMsg(msg, (neutrino_msg_data_t)data, false))
		delete[] data;
}

/* ------------------------------------------- transponders on the wire */

/* the protocol's delivery names: S, S2, C, T, T2 */
const char *deliveryName(delivery_system_t d)
{
	if (CFrontend::isSat(d))
		return d == DVB_S ? "S" : "S2";
	if (CFrontend::isCable(d))
		return "C";
	if (CFrontend::isTerr(d))
		return d == DVB_T ? "T" : "T2";
	return NULL;
}

uint32_t bandwidthHz(fe_bandwidth_t b)
{
	switch (b) {
	case BANDWIDTH_8_MHZ: return 8000000;
	case BANDWIDTH_7_MHZ: return 7000000;
	case BANDWIDTH_6_MHZ: return 6000000;
	case BANDWIDTH_5_MHZ: return 5000000;
	case BANDWIDTH_10_MHZ: return 10000000;
	case BANDWIDTH_1_712_MHZ: return 1712000;
	default: return 0;
	}
}

fe_bandwidth_t bandwidthOf(uint32_t hz)
{
	switch (hz) {
	case 8000000: return BANDWIDTH_8_MHZ;
	case 7000000: return BANDWIDTH_7_MHZ;
	case 6000000: return BANDWIDTH_6_MHZ;
	case 5000000: return BANDWIDTH_5_MHZ;
	case 10000000: return BANDWIDTH_10_MHZ;
	case 1712000: return BANDWIDTH_1_712_MHZ;
	default: return BANDWIDTH_AUTO;
	}
}

struct WireTp {
	FrontendParameters fe;
	int32_t position;
	uint16_t onid, tsid;
};

bool isSatDelivery(delivery_system_t d)
{
	return CFrontend::isSat(d);
}

/* the vtuner type a transponder needs */
std::string typeFor(delivery_system_t d)
{
	/* a channel's delivery system may be any of a family (S2X, C2 ...) */
	if (CFrontend::isSat(d))
		return "DVB-S2";
	if (CFrontend::isCable(d))
		return "DVB-C";
	return "DVB-T2";
}

bool tpToJson(const FrontendParameters &p, int32_t position, uint16_t onid, uint16_t tsid, Json::Value &j)
{
	static const char *const pol[] = { "H", "V", "L", "R" };
	const char *d = deliveryName(p.delsys);
	if (!d)
		return false;
	j["delivery"] = d;
	/* tenths of a degree, east positive; cable and terrestrial 0 */
	j["position"] = isSatDelivery(p.delsys) ? position : 0;
	j["frequency"] = p.frequency;
	j["symbolRate"] = p.symbol_rate;
	j["polarization"] = pol[p.polarization & 3];
	j["modulation"] = (int)p.modulation;
	j["fec"] = p.fec_inner == FEC_AUTO ? -1 : (int)p.fec_inner;
	j["inversion"] = (int)p.inversion;
	j["bandwidth"] = bandwidthHz(p.bandwidth);
	j["onid"] = onid;
	j["tsid"] = tsid;
	return true;
}

bool tpFromJson(const Json::Value &j, WireTp &tp)
{
	if (!j.isObject())
		return false;
	memset(&tp.fe, 0, sizeof(tp.fe));
	std::string d = j.get("delivery", "").asString(), p = j.get("polarization", "H").asString();
	if (d == "S")
		tp.fe.delsys = DVB_S;
	else if (d == "S2")
		tp.fe.delsys = DVB_S2;
	else if (d == "C")
		tp.fe.delsys = DVB_C;
	else if (d == "T")
		tp.fe.delsys = DVB_T;
	else if (d == "T2")
		tp.fe.delsys = DVB_T2;
	else
		return false;
	tp.fe.polarization = p == "V" ? 1 : p == "L" ? 2 : p == "R" ? 3 : 0;
	tp.position = j.get("position", 0).asInt();
	tp.fe.frequency = j.get("frequency", 0).asUInt();
	tp.fe.symbol_rate = j.get("symbolRate", 0).asUInt();
	int mod = j.get("modulation", -1).asInt();
	int fec = j.get("fec", -1).asInt();
	tp.fe.modulation = mod < 0 ? (isSatDelivery(tp.fe.delsys) ? (tp.fe.delsys == DVB_S2 ? PSK_8 : QPSK) : QAM_AUTO)
				   : (fe_modulation_t)mod;
	tp.fe.fec_inner = fec < 0 ? FEC_AUTO : (fe_code_rate_t)fec;
	tp.fe.inversion = (fe_spectral_inversion_t)j.get("inversion", (int)INVERSION_AUTO).asInt();
	tp.fe.bandwidth = bandwidthOf(j.get("bandwidth", 0).asUInt());
	tp.fe.code_rate_HP = FEC_AUTO;
	tp.fe.code_rate_LP = FEC_AUTO;
	tp.fe.transmission_mode = TRANSMISSION_MODE_AUTO;
	tp.fe.guard_interval = GUARD_INTERVAL_AUTO;
	tp.fe.hierarchy = HIERARCHY_AUTO;
	tp.fe.pilot = ZPILOT_AUTO;
	tp.fe.rolloff = ROLLOFF_35;
	tp.fe.plp_id = NO_STREAM_ID_FILTER;
	tp.fe.pls_mode = PLS_Gold;
	tp.fe.pls_code = 0;
	tp.onid = (uint16_t)j.get("onid", 0).asUInt();
	tp.tsid = (uint16_t)j.get("tsid", 0).asUInt();
	return tp.fe.frequency > 0;
}

/* the transponder of this box's own lists that matches the one asked for:
   its own tuning data (rolloff, pilot, PLS ...) */
bool findOwnTp(const WireTp &want, transponder &out)
{
	for (transponder_list_t::iterator it = transponders.begin(); it != transponders.end(); ++it) {
		transponder &t = it->second;
		bool sat = isSatDelivery(t.feparams.delsys);
		if (sat != isSatDelivery(want.fe.delsys))
			continue;
		if (sat && t.satellitePosition != want.position)
			continue;
		if (!sat && CFrontend::isCable(t.feparams.delsys) != (want.fe.delsys == DVB_C))
			continue;
		int df = (int)t.feparams.frequency - (int)want.fe.frequency;
		if (df < -2000 || df > 2000)
			continue;
		if (sat && (t.feparams.polarization & 1) != (want.fe.polarization & 1))
			continue;
		if (want.onid && want.tsid &&
		    (t.original_network_id != want.onid || t.transport_stream_id != want.tsid))
			continue;
		out = t;
		return true;
	}
	return false;
}

/* --------------------------------------------------------------- vtuner */

/* A virtual DVB frontend of the STB drivers (/dev/misc/vtunerN, Broadcom
   and HiSilicon drivers of oe-alliance boxes): opened and described (name,
   type, delivery systems) it shows up as one more frontend of adapter0;
   TS written to it reaches the demuxes routed to that frontend, and the
   driver tells which PIDs those demuxes filter (MSG_PIDLIST). enigma2 puts
   USB tuners behind it the same way (lib/dvb/dvb.cpp, eDVBUsbAdapter). */

/* enigma2 lib/dvb/dvb.cpp: the numbers differ between MIPS and ARM drivers */
#if _IOC_NONE > 0
const unsigned long VTUNER_GET_MESSAGE = 1, VTUNER_SET_RESPONSE = 2, VTUNER_SET_NAME = 3, VTUNER_SET_TYPE = 4,
		    VTUNER_SET_HAS_OUTPUTS = 5, VTUNER_SET_FE_INFO = 6;
#else
const unsigned long VTUNER_GET_MESSAGE = 11, VTUNER_SET_RESPONSE = 12, VTUNER_SET_NAME = 13, VTUNER_SET_TYPE = 14,
		    VTUNER_SET_HAS_OUTPUTS = 15, VTUNER_SET_FE_INFO = 16;
#endif
const unsigned long VTUNER_SET_DELSYS = 32, VTUNER_SET_ADAPTER = 33;
const int MSG_PIDLIST = 14;

struct VtMessage {
	int type;
	uint16_t pidlist[30];
	uint8_t pad[64]; /* the drivers copy more for other message types */
};

std::string vtunerPath(int i)
{
	return "/dev/misc/vtuner" + std::to_string(i);
}

/* Does a program (this one too) have the device open? The hd51 driver opens
   a vtuner in use once more and then unregisters its frontend twice: a kernel
   oops at the second close. So this is asked before opening one. */
bool vtunerInUse(const std::string &path)
{
	DIR *proc = opendir("/proc");
	if (!proc)
		return false;
	bool used = false;
	while (struct dirent *p = used ? NULL : readdir(proc)) {
		if (!isdigit((unsigned char)p->d_name[0]))
			continue;
		std::string dir = std::string("/proc/") + p->d_name + "/fd/";
		DIR *fds = opendir(dir.c_str());
		if (!fds)
			continue;
		while (struct dirent *f = used ? NULL : readdir(fds)) {
			char target[64];
			ssize_t n = readlink((dir + f->d_name).c_str(), target, sizeof(target));
			used = n == (ssize_t)path.size() && path.compare(0, path.size(), target, n) == 0;
		}
		closedir(fds);
	}
	closedir(proc);
	return used;
}

/* the NIM socket the driver made for a name: its frontend device */
int frontendOf(const std::string &name)
{
	std::ifstream in("/proc/bus/nim_sockets");
	std::string line;
	int socket_no = -1, found = -1, dev = -1;
	while (std::getline(in, line)) {
		int n;
		if (sscanf(line.c_str(), "NIM Socket %d:", &n) == 1) {
			if (found >= 0)
				break;
			socket_no = n;
			dev = -1;
			continue;
		}
		size_t p = line.find("Name:");
		if (p != std::string::npos && line.substr(p + 5).find(name) != std::string::npos)
			found = socket_no;
		int dd;
		if (sscanf(line.c_str(), " Frontend_Device: %d", &dd) == 1)
			dev = dd;
	}
	if (found < 0)
		return -1;
	return dev >= 0 ? dev : found;
}

#if HAVE_CST_HARDWARE || HAVE_MIPS_HARDWARE
const bool LEND_ONLY = true;
#else
const bool LEND_ONLY = false;
#endif

bool haveVTunerDevices()
{
	return !LEND_ONLY && access(vtunerPath(0).c_str(), F_OK) == 0;
}

/* The vtuner off the CI modules (/proc/stb/tsmux, set by libstb-hal), while
   it is there: the hd51 driver keeps a module's input on a vtuner that was
   closed, and the next write to that tuner's input is a kernel oops. */
void leaveCi(int frontend, int index)
{
	const std::string mux = "/proc/stb/tsmux/";
	auto read = [](const std::string &path) {
		std::string s;
		std::ifstream in(path);
		in >> s;
		return s;
	};
	std::string input = mux + "input" + std::to_string(frontend);
	if (read(input).compare(0, 2, "CI") == 0)
		std::ofstream(input) << (char)('A' + frontend);
	for (int i = 0; i < 4; i++) {
		std::string ci = mux + "ci" + std::to_string(i) + "_input";
		if (read(ci) == "VTUNER" + std::to_string(index))
			std::ofstream(ci) << 'A';
	}
}

class VTuner
{
	public:
		VTuner() : fd_(-1), index_(-1), frontend_(-1) {}
		~VTuner() { closeIt(); }

		/* the first free /dev/misc/vtunerN as a frontend of type ("DVB-S2",
		   "DVB-C", "DVB-T2") */
		bool openIt(const std::string &type, std::string &error)
		{
			closeIt();
			static std::mutex open_m; /* one looks for a free one at a time */
			std::lock_guard<std::mutex> l(open_m);
			for (int i = 0; i < MAX_VTUNERS && fd_ < 0; i++) {
				if (access(vtunerPath(i).c_str(), F_OK) != 0)
					break;
				if (vtunerInUse(vtunerPath(i)))
					continue;
				fd_ = ::open(vtunerPath(i).c_str(), O_RDWR | O_CLOEXEC);
				if (fd_ >= 0)
					index_ = i;
			}
			if (fd_ < 0) {
				error = haveVTunerDevices() ? "no free virtual tuner" : "no virtual tuners in the driver";
				return false;
			}
			struct dvb_frontend_info fi;
			memset(&fi, 0, sizeof(fi));
			uint8_t delsys[32];
			memset(delsys, 0, sizeof(delsys));
			if (type == "DVB-C") {
				fi.type = FE_QAM;
				fi.frequency_min = 47000000;
				fi.frequency_max = 862000000;
				fi.symbol_rate_min = 1000000;
				fi.symbol_rate_max = 7200000;
				fi.caps = (fe_caps)(FE_CAN_INVERSION_AUTO | FE_CAN_FEC_AUTO | FE_CAN_QAM_AUTO);
				delsys[0] = SYS_DVBC_ANNEX_A;
			} else if (type == "DVB-T2") {
				fi.type = FE_OFDM;
				fi.frequency_min = 47000000;
				fi.frequency_max = 862000000;
				fi.caps = (fe_caps)(FE_CAN_INVERSION_AUTO | FE_CAN_FEC_AUTO | FE_CAN_QAM_AUTO |
						    FE_CAN_TRANSMISSION_MODE_AUTO | FE_CAN_GUARD_INTERVAL_AUTO |
						    FE_CAN_HIERARCHY_AUTO | FE_CAN_2G_MODULATION);
				delsys[0] = SYS_DVBT;
				delsys[1] = SYS_DVBT2;
			} else {
				fi.type = FE_QPSK;
				fi.frequency_min = 950000;
				fi.frequency_max = 2150000;
				fi.symbol_rate_min = 1000000;
				fi.symbol_rate_max = 45000000;
				fi.caps = (fe_caps)(FE_CAN_INVERSION_AUTO | FE_CAN_FEC_AUTO | FE_CAN_QPSK | FE_CAN_2G_MODULATION);
				delsys[0] = SYS_DVBS;
				delsys[1] = SYS_DVBS2;
			}
			/* a name of its own: the NIM socket the driver makes is found by it */
			std::string name = "remote tuner " + std::to_string(index_);
			snprintf(fi.name, sizeof(fi.name), "%s", name.c_str());
			char nameBuf[64], typeBuf[16], outputs[4] = "no";
			memset(nameBuf, 0, sizeof(nameBuf));
			memset(typeBuf, 0, sizeof(typeBuf));
			snprintf(nameBuf, sizeof(nameBuf), "%s", name.c_str());
			snprintf(typeBuf, sizeof(typeBuf), "%s", type == "DVB-C" || type == "DVB-T2" ? type.c_str() : "DVB-S2");
			if (::ioctl(fd_, VTUNER_SET_NAME, nameBuf) < 0 || ::ioctl(fd_, VTUNER_SET_TYPE, typeBuf) < 0 ||
			    ::ioctl(fd_, VTUNER_SET_FE_INFO, &fi) < 0) {
				error = std::string("vtuner: ") + strerror(errno);
				closeIt();
				return false;
			}
			::ioctl(fd_, VTUNER_SET_DELSYS, delsys);
			::ioctl(fd_, VTUNER_SET_HAS_OUTPUTS, outputs);
			::ioctl(fd_, VTUNER_SET_ADAPTER, 0); /* refused by some drivers, not needed */
			frontend_ = frontendOf(name);
			if (frontend_ < 0 || access(("/dev/dvb/adapter0/frontend" + std::to_string(frontend_)).c_str(), F_OK) != 0) {
				error = "vtuner" + std::to_string(index_) + ": no frontend appeared";
				closeIt();
				return false;
			}
			leaveCi(frontend_, index_); /* left by a program that was killed */
			/* the HAL reads a frontend's TS off the demux device of its number
			   (and, without DYNAMIC_DEMUX, records off unit number + 1): a
			   frontend past them gets no data; later vtuners lie further out */
			bool no_demux = access(("/dev/dvb/adapter0/demux" + std::to_string(frontend_)).c_str(), F_OK) != 0;
#ifndef DYNAMIC_DEMUX
			no_demux = no_demux || frontend_ + 1 >= MAX_DMX_UNITS;
#endif
			if (no_demux) {
				error = "vtuner" + std::to_string(index_) + ": frontend " + std::to_string(frontend_) + " has no demux";
				closeIt();
				return false;
			}
			type_ = typeBuf;
			return true;
		}

		void closeIt()
		{
			if (fd_ >= 0) {
				if (frontend_ >= 0)
					leaveCi(frontend_, index_);
				::close(fd_);
			}
			fd_ = index_ = frontend_ = -1;
			type_.clear();
		}

		bool isOpen() const { return fd_ >= 0; }
		int fd() const { return fd_; }
		int index() const { return index_; }
		int frontend() const { return frontend_; }
		const std::string &type() const { return type_; }

		/* a message of the driver waits (POLLPRI): true + pids when it is a
		   new PID list */
		bool message(std::vector<uint16_t> &pids)
		{
			VtMessage m;
			memset(&m, 0, sizeof(m));
			memset(m.pidlist, 0xff, sizeof(m.pidlist));
			if (::ioctl(fd_, VTUNER_GET_MESSAGE, &m) < 0)
				return false;
			if (m.type == MSG_PIDLIST) {
				pids.clear();
				for (int i = 0; i < 30; i++)
					if (m.pidlist[i] != 0xffff)
						pids.push_back(m.pidlist[i]);
				return true; /* enigma2 answers none */
			}
			/* tuning, voltage, status: the other box does that; answered so a
			   caller of the frontend does not wait */
			::ioctl(fd_, VTUNER_SET_RESPONSE, &m);
			return false;
		}

		bool write(const uint8_t *data, size_t len)
		{
			/* The HiSilicon driver (hd60) holds back the first packets
			   until about eight are there: with only the PAT asked for
			   that takes longer than its reader waits. Null packets fill
			   a small write up. */
			const size_t MIN_WRITE = 16 * 188;
			std::vector<uint8_t> filled;
			if (len < MIN_WRITE) {
				filled.assign(data, data + len);
				while (filled.size() < MIN_WRITE) {
					size_t at = filled.size();
					filled.resize(at + 188, 0xff);
					const uint8_t null[4] = { 0x47, 0x1f, 0xff, 0x10 };
					memcpy(&filled[at], null, sizeof(null));
				}
				data = &filled[0];
				len = filled.size();
			}
			while (len > 0) {
				ssize_t n = ::write(fd_, data, len);
				if (n < 0 && errno == EINTR)
					continue;
				if (n <= 0)
					return false;
				data += n;
				len -= (size_t)n;
			}
			return true;
		}

	private:
		int fd_, index_, frontend_;
		std::string type_;
};

/* ------------------------------------------------------------- records */

struct Peer {
	std::string id, name, model, version, system, address;
	int api, stream;
	int v, vmin;       /* the versions it speaks */
	/* its abilities beyond the base; one is used only when both boxes list
	   it (this one lists none yet) */
	std::set<std::string> features;
	bool share;
	Json::Value tuners;
	Clock::time_point seen;
	Peer() : api(8090), stream(STREAM_PORT), v(PROTOCOL), vmin(PROTOCOL), share(false) {}
	/* the version both speak: the lower best one, if neither dropped it */
	int common() const { return std::min(v, PROTOCOL); }
	bool compatible() const { return common() >= std::max(vmin, PROTOCOL_MIN); }
	/* of two that are not compatible, this box is the older one */
	bool selfOlder() const { return PROTOCOL < vmin; }
	bool online() const { return !id.empty() && secondsSince(seen) < GONE_SECONDS; }
};

struct PairRequest {
	std::string name, pin;
	Clock::time_point expires;
	int tries;
};

/* a tuner of this box lent to another one */
struct Lease {
	std::string id, key, from, from_name;
	CFrontend *fe;
	Clock::time_point created;
	bool claimed;      /* STREAM came */
	bool tuning;       /* the lease request still tunes */
	bool reclaimed;    /* this box took it back */
	std::atomic<bool> stop;
	int sock;
	Lease() : fe(NULL), claimed(false), tuning(true), reclaimed(false), stop(false), sock(-1) {}
};

/* a tuner of another box used here */
struct Session {
	std::string key, box, box_name;
	int tuner;
	VTuner vt;
	CFrontend *fe;
	int sock;
	std::thread pump;
	std::atomic<bool> stop, active;
	std::mutex pids_m;
	std::vector<uint16_t> pids;
	Clock::time_point since;
	Session() : tuner(-1), fe(NULL), sock(-1), stop(false), active(false) {}
};

} // namespace

/* ------------------------------------------------------------- the module */

struct TunerShareImpl {
	std::mutex m;
	Json::Value cfg;
	std::string self_id;
	std::map<std::string, Peer> peers;
	std::map<std::string, PairRequest> pairs;
	std::map<std::string, std::shared_ptr<Lease> > leases;
	std::map<CFrontend *, std::shared_ptr<Lease> > lent;
	std::map<std::string, std::shared_ptr<Session> > sessions;
	std::map<std::string, Clock::time_point> lost;
	/* one frontend object per vtuner device, never deleted: zapit keeps
	   pointers to frontends */
	CFrontend *pool[MAX_VTUNERS];

	int udp_fd, listen_fd;
	std::thread hb_thread, accept_thread;
	std::atomic<bool> quit, announce_now;
	bool saved_old = false; /* cfg has news of the paired boxes that is not in the file */
	std::atomic<int> connections;
	bool started;

	/* setCaPids(); ca_changes counts what it changed */
	std::mutex ca_m;
	ca_pids::CaIds ca_caids;
	CTunerShare::CaPids ca_ecm;
	std::atomic<unsigned> ca_changes;

	TunerShareImpl() : udp_fd(-1), listen_fd(-1), quit(false), announce_now(false), connections(0), started(false), ca_changes(0), live_retry(false)
	{
		for (int i = 0; i < MAX_VTUNERS; i++)
			pool[i] = NULL;
	}

	/* -------------------------------------------------------- settings */

	void load()
	{
		std::string file = TS_CONFIG_FILE, err;
		Json::Value j;
		if (access(file.c_str(), R_OK) == 0 && parseJsonFromFile(file, &j, &err) && j.isObject())
			cfg = j;
		else
			cfg = Json::Value(Json::objectValue);
		self_id = cfg.get("id", "").asString();
		if (self_id.size() != 16) {
			self_id = randomHex(8);
			cfg["id"] = self_id;
			save();
		}
	}

	/* m held (or not started) */
	void save()
	{
		std::string tmp = std::string(TS_CONFIG_FILE) + ".tmp";
		int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
		if (fd < 0) {
			WARN("tunershare: cannot write %s: %m", tmp.c_str());
			return;
		}
		Json::StyledWriter w;
		std::string s = w.write(cfg);
		bool ok = ::write(fd, s.data(), s.size()) == (ssize_t)s.size();
		fsync(fd);
		close(fd);
		if (ok)
			rename(tmp.c_str(), TS_CONFIG_FILE);
		else
			unlink(tmp.c_str());
	}

	bool shareOn() { return cfg.get("share", false).asBool(); }
	bool useOn() { return !LEND_ONLY && cfg.get("use", true).asBool(); }
	bool offered(int fe)
	{
		return static_cast<const Json::Value &>(cfg)["offered"].get(std::to_string(fe), true).asBool();
	}

	std::string selfName()
	{
		std::string n = cfg.get("name", "").asString();
		if (!n.empty())
			return n;
		char host[64];
		if (gethostname(host, sizeof(host)) == 0 && host[0]) {
			host[sizeof(host) - 1] = 0;
			return host;
		}
		return get_hwcaps()->boxname;
	}

	/* ----------------------------------------------------- own tuners */

	/* what an own tuner receives: types and satellites */
	static void describe(CFrontend *fe, Json::Value &x)
	{
		x["types"] = Json::Value(Json::arrayValue);
		x["satellites"] = Json::Value(Json::arrayValue);
		if (fe->hasSat()) {
			x["types"].append("DVB-S2");
			satellite_map_t &sm = fe->getSatellites();
			for (sat_iterator_t it = sm.begin(); it != sm.end(); ++it)
				if (it->second.configured)
					x["satellites"].append((int)it->first);
		}
		if (fe->hasCable())
			x["types"].append("DVB-C");
		if (fe->hasTerr())
			x["types"].append("DVB-T2");
	}

	/* may an own tuner be lent at all (m held) */
	bool lendable(CFrontend *fe)
	{
		return fe && !fe->isRemote() && fe->getMode() == CFrontend::FE_MODE_INDEPENDENT && offered(fe->getNumber());
	}

	/* a PiP does not lock its tuner */
	static bool usedByPip(CFrontend *fe)
	{
#if ENABLE_PIP
		for (int i = 0; i < 3; i++)
			if (CZapit::getInstance()->GetPipFrontend(i) == fe)
				return true;
#endif
		return false;
	}

	/* is it free for a lease now (CFEManager mutex and m held) */
	bool freeToLend(CFrontend *fe)
	{
		if (!lendable(fe) || fe->Locked() || lent.count(fe) || usedByPip(fe))
			return false;
		/* in standby the live tuner is free, the EPG scan of standby too */
		bool standby = CZapit::getInstance()->isStandby() || CZapit::getInstance()->isStandbyEpgScan();
		return standby || fe != CFEManager::getInstance()->getLiveFE();
	}

	static bool canReceive(CFrontend *fe, const WireTp &tp)
	{
		if (!fe->supportsDelivery(tp.fe.delsys))
			return false;
		if (isSatDelivery(tp.fe.delsys)) {
			satellite_map_t &sm = fe->getSatellites();
			sat_iterator_t it = sm.find(tp.position);
			return it != sm.end() && it->second.configured;
		}
		return true;
	}

	/* -------------------------------------------------------- heartbeat */

	void announce()
	{
		Json::Value j;
		j["evo"] = "tunershare"; /* the protocol's name */
		j["v"] = PROTOCOL;
		j["vmin"] = PROTOCOL_MIN;
		j["features"] = Json::Value(Json::arrayValue);
		Json::Value tuners(Json::arrayValue);
		CFEManager *fem = CFEManager::getInstance();
		fem->Lock();
		{
			std::lock_guard<std::mutex> l(m);
			j["id"] = self_id;
			j["name"] = selfName();
			j["model"] = std::string(get_hwcaps()->boxvendor) + " " + get_hwcaps()->boxname;
			j["version"] = std::string("neutrino ") + PACKAGE_VERSION;
			j["system"] = "neutrino";
			j["api"] = STREAM_PORT; /* the stream port answers the lease too */
			j["stream"] = STREAM_PORT;
			j["share"] = shareOn();
			if (shareOn()) {
				for (int i = 0; i < fem->getFrontendCount(); i++) {
					CFrontend *fe = fem->getFE(i);
					if (!lendable(fe))
						continue;
					Json::Value x;
					x["tuner"] = fe->getNumber();
					x["name"] = fe->getName();
					describe(fe, x);
					x["free"] = freeToLend(fe);
					tuners.append(x);
				}
			}
		}
		fem->Unlock();
		j["tuners"] = tuners;
		std::string msg = compactJson(j);
		/* the limited broadcast and every interface's own one */
		std::set<uint32_t> to;
		to.insert(INADDR_BROADCAST);
		struct ifaddrs *ifs = NULL;
		if (getifaddrs(&ifs) == 0) {
			for (struct ifaddrs *i = ifs; i; i = i->ifa_next)
				if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_BROADCAST) &&
				    !(i->ifa_flags & IFF_LOOPBACK) && i->ifa_broadaddr)
					to.insert(ntohl(((struct sockaddr_in *)i->ifa_broadaddr)->sin_addr.s_addr));
			freeifaddrs(ifs);
		}
		for (std::set<uint32_t>::iterator a = to.begin(); a != to.end(); ++a) {
			struct sockaddr_in sa;
			memset(&sa, 0, sizeof(sa));
			sa.sin_family = AF_INET;
			sa.sin_port = htons(HEARTBEAT_PORT);
			sa.sin_addr.s_addr = htonl(*a);
			sendto(udp_fd, msg.data(), msg.size(), 0, (struct sockaddr *)&sa, sizeof(sa));
		}
	}

	/* m held. What is saved of a paired box (in "boxes" or "clients") as
	   its heartbeat has it now: pairing saw it once, name and address change.
	   true: something changed */
	bool refreshSaved(const char *list, const Peer &p)
	{
		if (!static_cast<const Json::Value &>(cfg)[list].isMember(p.id))
			return false;
		Json::Value &c = cfg[list][p.id];
		Json::Value was = c;
		if (!p.name.empty())
			c["name"] = p.name;
		c["address"] = p.address;
		c["system"] = p.system;
		return c != was;
	}

	/* m held. The system that answers at the address of a box that is not
	   heard: neutrino and evo on one box have an id each, as has a box after
	   a reset. Empty: nobody is there */
	std::string runningAt(const std::string &id, const std::string &address)
	{
		for (std::map<std::string, Peer>::iterator it = peers.begin(); it != peers.end(); ++it)
			if (it->first != id && it->second.online() && !address.empty() && it->second.address == address)
				return it->second.system;
		return "";
	}

	void heard(const std::string &msg, uint32_t from)
	{
		if (!privateIPv4(from))
			return;
		Json::Value j;
		if (!parseJson(msg, j) || !j.isObject() || j.get("evo", "").asString() != "tunershare" || !j["v"].isInt() ||
		    j["v"].asInt() < 1)
			return;
		std::string id = j.get("id", "").asString();
		if (id.empty() || id == self_id || id.size() > 32)
			return;
		std::lock_guard<std::mutex> l(m);
		Peer &p = peers[id];
		bool fresh = !p.online();
		p.id = id;
		p.name = j.get("name", "").asString().substr(0, 60);
		p.model = j.get("model", "").asString().substr(0, 30);
		p.version = j.get("version", "").asString().substr(0, 30);
		/* the software it runs; boxes without the field: neutrino names
		   itself in "version", any other is evo */
		p.system = j["system"].isString() ? j["system"].asString().substr(0, 20) :
			   p.version.compare(0, 9, "neutrino ") == 0 ? "neutrino" : "evo";
		p.address = ipText(from);
		p.api = j.get("api", 8090).asInt();
		p.stream = j.get("stream", STREAM_PORT).asInt();
		p.v = j["v"].asInt();
		p.vmin = j["vmin"].isInt() ? std::min(j["vmin"].asInt(), p.v) : p.v;
		p.features.clear();
		if (j["features"].isArray())
			for (Json::Value::ArrayIndex i = 0; i < j["features"].size() && i < 64; i++)
				if (j["features"][i].isString())
					p.features.insert(j["features"][i].asString().substr(0, 40));
		/* the rest of another protocol's heartbeat may mean something else */
		p.share = p.compatible() && j.get("share", false).asBool();
		p.tuners = p.compatible() && j["tuners"].isArray() ? j["tuners"] : Json::Value(Json::arrayValue);
		p.seen = Clock::now();
		bool changed = refreshSaved("boxes", p);
		changed = refreshSaved("clients", p) || changed;
		saved_old = saved_old || changed;
		if (fresh) {
			/* written when a box comes only: two boxes with the same id (a
			   copied configuration) would write the flash every 5 s */
			if (saved_old) {
				saved_old = false;
				save();
			}
			if (p.compatible())
				INFO("tunershare: box %s (%s, %s) in the network", p.name.c_str(), p.model.c_str(), p.address.c_str());
			else
				INFO("tunershare: box %s (%s) speaks protocol %d-%d, this one %d-%d: %s needs an update", p.name.c_str(),
				     p.address.c_str(), p.vmin, p.v, PROTOCOL_MIN, PROTOCOL, p.selfOlder() ? "this box" : "that box");
			announce_now = true; /* so it knows this one at once */
		}
	}

	void heartbeatLoop()
	{
		set_threadname("zap:tsharehb");
		Clock::time_point last = Clock::now() - std::chrono::seconds(HEARTBEAT_SECONDS);
		while (!quit) {
			if (announce_now || secondsSince(last) >= HEARTBEAT_SECONDS) {
				announce_now = false;
				announce();
				last = Clock::now();
			}
			struct pollfd p = { udp_fd, POLLIN, 0 };
			if (poll(&p, 1, 500) > 0 && (p.revents & POLLIN)) {
				char buf[8192];
				struct sockaddr_in from;
				socklen_t fl = sizeof(from);
				ssize_t n = recvfrom(udp_fd, buf, sizeof(buf), 0, (struct sockaddr *)&from, &fl);
				if (n > 0)
					heard(std::string(buf, (size_t)n), ntohl(from.sin_addr.s_addr));
			}
			housekeeping();
		}
	}

	/* leases nobody took up, pairing requests that ran out, remote tuners
	   nothing uses */
	void housekeeping()
	{
		std::vector<std::shared_ptr<Lease> > stale;
		{
			std::lock_guard<std::mutex> l(m);
			for (std::map<std::string, std::shared_ptr<Lease> >::iterator it = leases.begin(); it != leases.end(); ++it)
				if (!it->second->claimed && !it->second->tuning && secondsSince(it->second->created) > LEASE_CLAIM_SECONDS)
					stale.push_back(it->second);
			for (std::map<std::string, PairRequest>::iterator it = pairs.begin(); it != pairs.end();)
				if (Clock::now() > it->second.expires)
					pairs.erase(it++);
				else
					++it;
			for (std::map<std::string, Clock::time_point>::iterator it = lost.begin(); it != lost.end();)
				if (secondsSince(it->second) > LOST_SECONDS)
					lost.erase(it++);
				else
					++it;
		}
		for (size_t i = 0; i < stale.size(); i++) {
			INFO("tunershare: lease %s not taken up", stale[i]->id.c_str());
			endLease(stale[i]);
		}
		CFEManager *fem = CFEManager::getInstance();
		fem->Lock();
		releaseUnused(fem->getLiveFE(), false);
		fem->Unlock();
	}

	/* --------------------------------------------- server: connections */

	void acceptLoop()
	{
		set_threadname("zap:tshare");
		while (!quit) {
			struct pollfd p = { listen_fd, POLLIN, 0 };
			if (poll(&p, 1, 500) <= 0)
				continue;
			struct sockaddr_in from;
			socklen_t fl = sizeof(from);
			int fd = accept4(listen_fd, (struct sockaddr *)&from, &fl, SOCK_CLOEXEC);
			if (fd < 0)
				continue;
			uint32_t addr = ntohl(from.sin_addr.s_addr);
			if (!privateIPv4(addr) || connections >= MAX_CONNECTIONS) {
				close(fd);
				continue;
			}
			connections++;
			std::thread t([this, fd, addr] {
				set_threadname("zap:tsharecon");
				connection(fd, addr);
				close(fd);
				connections--;
			});
			t.detach();
		}
	}

	void connection(int fd, uint32_t addr)
	{
		struct timeval tv = { 3, 0 };
		setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
		std::string buf, line;
		if (!readLine(fd, buf, line, 5000))
			return;
		if (line.compare(0, 5, "POST ") == 0 || line.compare(0, 4, "GET ") == 0 || line.compare(0, 7, "DELETE ") == 0) {
			http(fd, line, buf, addr);
			return;
		}
		size_t sp = line.find(' ');
		std::string cmd = line.substr(0, sp);
		Json::Value j;
		if (sp == std::string::npos || !parseJson(line.substr(sp + 1), j) || !j.isObject()) {
			sendAll(fd, errLine("bad-request", "not understood"));
			return;
		}
		if (cmd == "PAIR")
			sendAll(fd, pairRequest(j));
		else if (cmd == "PIN")
			sendAll(fd, pinCheck(j, addr));
		else if (cmd == "STREAM")
			stream(fd, j, buf);
		else
			sendAll(fd, errLine("bad-request", "unknown: " + cmd));
	}

	/* -------------------------------------------------- server: pairing */

	std::string pairRequest(const Json::Value &j)
	{
		std::string id = j.get("id", "").asString(), name = j.get("name", "").asString().substr(0, 40);
		std::string pin;
		{
			std::lock_guard<std::mutex> l(m);
			if (!shareOn())
				return errLine("share-off", selfName() + " does not lend its tuners");
			if (id.empty() || id.size() > 32)
				return errLine("bad-request", "id missing");
			if (pairs.size() >= 4 && !pairs.count(id))
				return errLine("busy", "too many requests");
			if (CZapit::getInstance()->isStandby())
				return errLine("standby", selfName() + " is in standby: nobody sees the PIN");
			PairRequest &p = pairs[id];
			p.name = name.empty() ? id : name;
			p.pin = std::to_string(strtoul(randomHex(4).c_str(), NULL, 16) % 900000 + 100000);
			p.expires = Clock::now() + std::chrono::minutes(2);
			p.tries = 0;
			pin = p.pin;
			name = p.name;
		}
		char text[512];
		snprintf(text, sizeof(text), loc(LOCALE_TUNERSHARE_PAIR_REQUEST,
			 "Tuner sharing: %s wants to use the tuners of this box. PIN: %s"), name.c_str(), pin.c_str());
		showOnTv(NeutrinoMessages::EVT_EXTMSG, text, 120);
		INFO("tunershare: pairing request from %s", name.c_str());
		return "OK\n";
	}

	std::string pinCheck(const Json::Value &j, uint32_t addr)
	{
		std::string id = j.get("id", "").asString(), pin = j.get("pin", "").asString(), name, token;
		{
			std::lock_guard<std::mutex> l(m);
			std::map<std::string, PairRequest>::iterator it = pairs.find(id);
			if (it == pairs.end() || Clock::now() > it->second.expires)
				return errLine("no-request", "no pairing request (expired?)");
			if (it->second.pin != pin) {
				if (++it->second.tries >= 3) {
					pairs.erase(it);
					return errLine("wrong-pin", "wrong PIN, request dropped");
				}
				return errLine("wrong-pin", "wrong PIN");
			}
			name = it->second.name;
			pairs.erase(it);
			token = randomHex(32);
			Json::Value &c = cfg["clients"][id];
			c["name"] = name;
			c["token"] = token;
			c["address"] = ipText(addr);
			std::map<std::string, Peer>::iterator p = peers.find(id);
			if (p != peers.end())
				refreshSaved("clients", p->second);
			save();
		}
		INFO("tunershare: paired with %s (%s)", name.c_str(), ipText(addr).c_str());
		Json::Value a;
		a["token"] = token;
		a["name"] = selfName();
		return "OK " + compactJson(a) + "\n";
	}

	/* ---------------------------------------------- server: HTTP lease */

	static void httpAnswer(int fd, int code, const Json::Value &body)
	{
		const char *reason = code == 201 ? "Created" : code == 200 ? "OK" : code == 400 ? "Bad Request" :
				     code == 401 ? "Unauthorized" : code == 403 ? "Forbidden" : code == 404 ? "Not Found" :
				     code == 409 ? "Conflict" : "Error";
		std::string b = compactJson(body);
		std::string h = "HTTP/1.1 " + std::to_string(code) + " " + reason + "\r\nContent-Type: application/json\r\n"
				"Content-Length: " + std::to_string(b.size()) + "\r\nConnection: close\r\n\r\n";
		sendAll(fd, h + b);
	}

	static void httpError(int fd, int code, const std::string &err, const std::string &message)
	{
		Json::Value e;
		e["error"] = err;
		e["message"] = message;
		httpAnswer(fd, code, e);
	}

	void http(int fd, const std::string &request_line, std::string &buf, uint32_t /*addr*/)
	{
		std::string line, auth;
		size_t length = 0;
		bool expect = false;
		for (;;) {
			if (!readLine(fd, buf, line, 5000))
				return;
			if (line.empty())
				break;
			size_t c = line.find(':');
			if (c == std::string::npos)
				continue;
			std::string name = line.substr(0, c), value = line.substr(c + 1);
			while (!value.empty() && value[0] == ' ')
				value.erase(0, 1);
			for (size_t i = 0; i < name.size(); i++)
				name[i] = (char)tolower(name[i]);
			if (name == "content-length")
				length = strtoul(value.c_str(), NULL, 10);
			else if (name == "authorization")
				auth = value;
			else if (name == "expect")
				expect = true;
		}
		if (length > 65536) {
			httpError(fd, 400, "too-large", "body too large");
			return;
		}
		if (expect)
			sendAll(fd, std::string("HTTP/1.1 100 Continue\r\n\r\n"));
		Clock::time_point start = Clock::now();
		while (buf.size() < length && secondsSince(start) < 5) {
			struct pollfd p = { fd, POLLIN, 0 };
			if (poll(&p, 1, 1000) <= 0)
				continue;
			char b[4096];
			ssize_t n = recv(fd, b, sizeof(b), 0);
			if (n <= 0)
				return;
			buf.append(b, (size_t)n);
		}
		std::string path = request_line.substr(request_line.find(' ') + 1);
		path = path.substr(0, path.find(' '));
		if (request_line.compare(0, 5, "POST ") != 0 || path != "/api/tunershare/lease") {
			httpError(fd, 404, "not-found", "unknown route");
			return;
		}
		std::string token;
		if (auth.compare(0, 7, "Bearer ") == 0)
			token = auth.substr(7);
		Json::Value b;
		if (!parseJson(buf.substr(0, length), b) || !b.isObject()) {
			httpError(fd, 400, "bad-request", "body is no JSON object");
			return;
		}
		leaseRequest(fd, b, token);
	}

	void leaseRequest(int fd, const Json::Value &b, const std::string &token)
	{
		std::string from = b.get("from", "").asString(), from_name;
		{
			std::lock_guard<std::mutex> l(m);
			const Json::Value &c = static_cast<const Json::Value &>(cfg)["clients"];
			if (from.empty() || !c.isMember(from) || !sameSecret(c[from].get("token", "").asString(), token)) {
				httpError(fd, 401, "unauthorized", "not paired with " + selfName());
				return;
			}
			if (!shareOn()) {
				httpError(fd, 403, "share-off", selfName() + " does not lend its tuners");
				return;
			}
			from_name = c[from].get("name", from).asString();
		}
		int v = b.get("v", 1).isInt() ? b.get("v", 1).asInt() : 0;
		if (v < PROTOCOL_MIN || v > PROTOCOL) {
			httpError(fd, 409, "incompatible", selfName() + " speaks protocol " + std::to_string(PROTOCOL_MIN) + "-" +
				  std::to_string(PROTOCOL));
			return;
		}
		WireTp tp;
		if (!tpFromJson(b["tp"], tp)) {
			httpError(fd, 400, "bad-tp", "transponder missing");
			return;
		}
		/* this box's own tuning data where it knows the transponder */
		transponder own;
		bool known = findOwnTp(tp, own);
		if (known) {
			tp.fe = own.feparams;
			tp.onid = own.original_network_id;
			tp.tsid = own.transport_stream_id;
		}
		std::shared_ptr<Lease> le = std::make_shared<Lease>();
		le->id = randomHex(8);
		le->key = randomHex(16);
		le->from = from;
		le->from_name = from_name;
		le->created = Clock::now();
		int want = b.get("tuner", -1).asInt();
		/* a retune: the other box closed the stream of its lease on that
		   tuner and asks again at once; the old lease ends first */
		std::shared_ptr<Lease> old;
		{
			std::lock_guard<std::mutex> l(m);
			for (std::map<std::string, std::shared_ptr<Lease> >::iterator it = leases.begin(); it != leases.end(); ++it)
				if (it->second->from == from && it->second->fe->getNumber() == want)
					old = it->second;
			if (old) {
				old->stop = true;
				if (old->sock >= 0)
					shutdown(old->sock, SHUT_RDWR);
			}
		}
		if (old) {
			bool idle;
			{
				std::lock_guard<std::mutex> l(m);
				idle = !old->claimed && !old->tuning;
			}
			if (idle)
				endLease(old);
			for (int i = 0; i < 60; i++) {
				{
					std::lock_guard<std::mutex> l(m);
					if (!lent.count(old->fe))
						break;
				}
				usleep(50000);
			}
		}
		CFrontend *fe = NULL;
		bool standby = false;
		/* pick and mark under the frontend manager's mutex: zapit's own picks
		   see the mark from now on */
		CFEManager *fem = CFEManager::getInstance();
		fem->Lock();
		{
			std::lock_guard<std::mutex> l(m);
			for (int pass = 0; pass < 2 && !fe; pass++)
				for (int i = 0; i < fem->getFrontendCount() && !fe; i++) {
					CFrontend *f = fem->getFE(i);
					if ((pass == 0) != (f && f->getNumber() == want))
						continue;
					if (f && freeToLend(f) && canReceive(f, tp))
						fe = f;
				}
			if (fe) {
				le->fe = fe;
				lent[fe] = le;
				leases[le->id] = le;
			}
			standby = CZapit::getInstance()->isStandby();
		}
		fem->Unlock();
		if (!fe) {
			httpError(fd, 409, "no-tuner", selfName() + ": no free tuner for this transponder");
			return;
		}
		announce_now = true;
		INFO("tunershare: tuner %d for %s: %d %c", fe->getNumber(), from_name.c_str(), tp.fe.frequency,
		     transponder::pol(tp.fe.polarization));
		if (standby)
			fe->Open(true);
		bool ok = false;
		if (!le->stop) {
			if (known)
				fe->setTsidOnid(own.transponder_id);
			fe->setCurrentSatellitePosition(tp.position);
			fe->setInput(tp.position, tp.fe.frequency, tp.fe.polarization);
			if (isSatDelivery(tp.fe.delsys)) {
				int wait = fe->driveToSatellitePosition(tp.position);
				for (int i = 0; i < wait && !le->stop; i++)
					sleep(1);
			}
			if (!le->stop)
				ok = fe->tuneFrequency(&tp.fe, false) && fe->tuned;
		}
		{
			std::lock_guard<std::mutex> l(m);
			le->tuning = false;
			le->created = Clock::now();
		}
		if (!ok || le->stop) {
			endLease(le);
			httpError(fd, 409, "no-lock", selfName() + ": the tuner did not lock");
			return;
		}
		Json::Value j;
		j["lease"] = le->id;
		j["key"] = le->key;
		j["tuner"] = fe->getNumber();
		j["stream"] = STREAM_PORT;
		httpAnswer(fd, 201, j);
	}

	/* the lease is over: the tuner is this box's again */
	void endLease(std::shared_ptr<Lease> le)
	{
		bool reclaimed;
		{
			std::lock_guard<std::mutex> l(m);
			if (!leases.count(le->id))
				return;
			leases.erase(le->id);
			reclaimed = le->reclaimed;
		}
		CFrontend *fe = le->fe;
		/* the next own use tunes again */
		fe->tuned = false;
		fe->setTsidOnid(0);
		if (!reclaimed && CZapit::getInstance()->isStandby() && !fe->Locked())
			fe->Close();
		{
			std::lock_guard<std::mutex> l(m);
			lent.erase(fe);
		}
		INFO("tunershare: tuner %d back from %s", fe->getNumber(), le->from_name.c_str());
		announce_now = true;
	}

	/* ------------------------------------------------- server: stream */

	void stream(int fd, const Json::Value &j, std::string &buf)
	{
		std::shared_ptr<Lease> le;
		{
			std::lock_guard<std::mutex> l(m);
			std::map<std::string, std::shared_ptr<Lease> >::iterator it = leases.find(j.get("lease", "").asString());
			if (it != leases.end() && !it->second->claimed && !it->second->tuning &&
			    sameSecret(it->second->key, j.get("key", "").asString())) {
				le = it->second;
				le->claimed = true;
				le->sock = fd;
			}
		}
		if (!le) {
			sendAll(fd, errLine("no-lease", "unknown lease"));
			return;
		}
#ifdef DYNAMIC_DEMUX
		/* a demux of the pool, held while the stream runs */
		transponder_id_t tp = le->fe->getTsidOnid();
		int dnum = CFEManager::getInstance()->getDemux(tp, le->fe->getNumber());
		if (!dnum || !CFEManager::getInstance()->lockDemux(dnum, tp, le->fe->getNumber())) {
			WARN("tunershare: no free demux for %s", le->from_name.c_str());
			sendAll(fd, errLine("no-demux", selfName() + " has no free demux"));
			{
				std::lock_guard<std::mutex> l(m);
				le->sock = -1;
			}
			endLease(le);
			return;
		}
#else
		int dnum = le->fe->getNumber() + 1;
#endif
		INFO("tunershare: tuner %d to %s (demux %d)", le->fe->getNumber(), le->from_name.c_str(), dnum);
		int snd = 2 << 20;
		setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &snd, sizeof(snd));
		if (!le->stop && sendAll(fd, std::string("OK\n")))
			streamLoop(fd, *le, dnum, buf);
		{
			std::lock_guard<std::mutex> l(m);
			le->sock = -1;
		}
		endLease(le);
#ifdef DYNAMIC_DEMUX
		/* after the lease: it takes the frontend manager's mutex, which
		   whoever takes the tuner back holds while waiting for its end */
		CFEManager::getInstance()->unlockDemux(dnum);
#endif
	}

	void streamLoop(int fd, Lease &le, int dnum, std::string &buf)
	{
		cDemux *dmx = NULL;
		std::set<uint16_t> cur;
		uint16_t first = 0;
		const int size = 188 * 348;
		unsigned char *data = new unsigned char[size];
		cDemux::SetSource(dnum, le.fe->getNumber());
		while (!quit && !le.stop) {
			std::string line;
			while (buf.find('\n') != std::string::npos && readLine(fd, buf, line, 0)) {
				if (line.compare(0, 4, "PIDS") != 0)
					continue;
				std::set<uint16_t> want;
				const char *s = line.c_str() + 4;
				char *e;
				for (long v; (v = strtol(s, &e, 10)), e != s; s = e)
					if (v >= 0 && v < 0x1fff && want.size() < 64 && !(v >= 2 && v <= 0xf))
						want.insert((uint16_t)v);
				if (want == cur)
					continue;
				/* a PID gone: the filter anew (cDemux removes PIDs only for
				   cRecord); new ones are added to the running one */
				bool gone = false;
				for (std::set<uint16_t>::iterator it = cur.begin(); it != cur.end(); ++it)
					if (!want.count(*it))
						gone = true;
				if (dmx && gone) {
					delete dmx;
					dmx = NULL;
					cur.clear();
				}
				if (!want.empty() && !dmx) {
					dmx = new cDemux(dnum);
					dmx->Open(DMX_TP_CHANNEL, NULL, 2 * 1024 * 1024);
					std::set<uint16_t>::iterator it = want.begin();
					first = *it;
					dmx->pesFilter(first);
					for (++it; it != want.end(); ++it)
						dmx->addPid(*it);
					dmx->Start(true);
				} else if (dmx) {
					for (std::set<uint16_t>::iterator it = want.begin(); it != want.end(); ++it)
						if (!cur.count(*it))
							dmx->addPid(*it);
				}
				cur = want;
			}
			struct pollfd p = { fd, POLLIN, 0 };
			int r = poll(&p, 1, dmx ? 0 : 200);
			if (r < 0 && errno != EINTR)
				break;
			if (r > 0 && (p.revents & (POLLIN | POLLHUP | POLLERR))) {
				char b[2048];
				ssize_t n = recv(fd, b, sizeof(b), 0);
				if (n <= 0)
					break; /* the other box closed */
				buf.append(b, (size_t)n);
				if (buf.size() > 65536)
					break;
			}
			if (dmx) {
				int n = dmx->Read(data, size, 100);
				if (n > 0 && !sendAll(fd, (const char *)data, (size_t)n))
					break; /* too slow or gone */
			}
		}
		delete dmx;
		delete[] data;
	}

	/* --------------------------------------------- client: remote tuners */

	/* a remote tuner of the heartbeats */
	struct Candidate {
		std::string key, box, box_name;
		int tuner;
		bool free;
		Json::Value info;
	};

	/* m held */
	std::vector<Candidate> candidates()
	{
		std::vector<Candidate> out;
		if (!useOn())
			return out;
		for (std::map<std::string, Peer>::iterator it = peers.begin(); it != peers.end(); ++it) {
			Peer &p = it->second;
			const Json::Value &b = static_cast<const Json::Value &>(cfg)["boxes"][p.id];
			if (!p.online() || !p.compatible() || !p.share || b.get("token", "").asString().empty() ||
			    !b.get("use", true).asBool())
				continue;
			for (Json::Value::ArrayIndex i = 0; i < p.tuners.size(); i++) {
				const Json::Value &t = p.tuners[i];
				Candidate c;
				c.box = p.id;
				c.box_name = p.name;
				c.tuner = t.get("tuner", -1).asInt();
				c.key = p.id + "/" + std::to_string(c.tuner);
				c.free = t.get("free", false).asBool() && !lost.count(c.key);
				c.info = t;
				out.push_back(c);
			}
		}
		return out;
	}

	static bool fits(const Json::Value &t, CZapitChannel *channel)
	{
		delivery_system_t d = channel->delsys;
		std::string want = typeFor(d);
		bool type = false;
		const Json::Value &types = t["types"];
		for (Json::Value::ArrayIndex i = 0; i < types.size(); i++) {
			std::string ty = types[i].asString();
			if (ty == want || (want == "DVB-S2" && ty == "DVB-S") || (want == "DVB-T2" && ty == "DVB-T" && d == DVB_T))
				type = true;
		}
		if (!type)
			return false;
		if (!CFrontend::isSat(d))
			return true;
		const Json::Value &sats = t["satellites"];
		for (Json::Value::ArrayIndex i = 0; i < sats.size(); i++)
			if (sats[i].asInt() == channel->getSatellitePosition())
				return true;
		return false;
	}

	/* the frontend object of a vtuner device, made like a remote one of
	   that number */
	CFrontend *poolFrontend(const VTuner &vt, const std::string &box_name)
	{
		int i = vt.index();
		if (!pool[i])
			pool[i] = new CFrontend(vt.frontend(), 0);
		std::string name = "Remote: " + box_name;
		uint32_t mask = vt.type() == "DVB-C" ? (uint32_t)DVB_C :
				vt.type() == "DVB-T2" ? (uint32_t)(DVB_T | DVB_T2) : (uint32_t)(DVB_S | DVB_S2 | DVB_S2X);
		fe_type_t type = vt.type() == "DVB-C" ? FE_QAM : vt.type() == "DVB-T2" ? FE_OFDM : FE_QPSK;
		pool[i]->setRemote(vt.frontend(), mask, type, name.c_str());
		return pool[i];
	}

	/* CFEManager mutex held */
	CFrontend *allocateRemote(CZapitChannel *channel, CFrontend *livefe, bool forrecord)
	{
		if (!haveVTunerDevices())
			return NULL;
		std::string type = typeFor(channel->delsys);
		std::lock_guard<std::mutex> l(m);
		if (!useOn())
			return NULL;
		std::vector<Candidate> cands = candidates();
		DBG("tunershare: %d remote tuners for %s (%s, delsys 0x%x, position %d)\n", (int)cands.size(),
		    channel->getName().c_str(), type.c_str(), (unsigned)channel->delsys, channel->getSatellitePosition());
		std::map<std::string, Json::Value> info;
		for (size_t i = 0; i < cands.size(); i++)
			info[cands[i].key] = cands[i].info;
		/* one on the same transponder already: shared */
		for (std::map<std::string, std::shared_ptr<Session> >::iterator it = sessions.begin(); it != sessions.end(); ++it) {
			Session &s = *it->second;
			if (s.active && s.fe->tuned && s.fe->sameTsidOnid(channel->getTransponderId())) {
				s.since = Clock::now();
				return s.fe;
			}
		}
		/* one nothing holds (live TV leaving it, or one not yet used): tuned
		   again; a recording takes a new one first */
		for (int pass = forrecord ? 1 : 0; pass < 2; pass++)
			for (std::map<std::string, std::shared_ptr<Session> >::iterator it = sessions.begin(); it != sessions.end(); ++it) {
				Session &s = *it->second;
				if (s.fe->Locked() || (pass == 0) != (s.fe == livefe) || !info.count(s.key) ||
				    lost.count(s.key) || s.vt.type() != type || !fits(info[s.key], channel))
					continue;
				s.since = Clock::now();
				return s.fe;
			}
		/* a free one of another box */
		for (size_t i = 0; i < cands.size(); i++) {
			Candidate &c = cands[i];
			if (!c.free || sessions.count(c.key) || !fits(c.info, channel)) {
				DBG("tunershare: remote tuner %s not taken: free %d, in use %d, fits %d\n", c.key.c_str(), c.free,
				    (int)sessions.count(c.key), fits(c.info, channel));
				continue;
			}
			std::shared_ptr<Session> s = std::make_shared<Session>();
			std::string err;
			if (!s->vt.openIt(type, err)) {
				WARN("tunershare: %s", err.c_str());
				return NULL;
			}
			s->key = c.key;
			s->box = c.box;
			s->box_name = c.box_name;
			s->tuner = c.tuner;
			s->fe = poolFrontend(s->vt, c.box_name);
			s->since = Clock::now();
			sessions[c.key] = s;
			INFO("tunershare: tuner %d of %s on frontend %d", c.tuner, c.box_name.c_str(), s->vt.frontend());
			return s->fe;
		}
		return NULL;
	}

	bool canTuneRemote(CZapitChannel *channel)
	{
		if (!haveVTunerDevices())
			return false;
		std::lock_guard<std::mutex> l(m);
		std::vector<Candidate> cands = candidates();
		for (size_t i = 0; i < cands.size(); i++)
			if ((cands[i].free || sessions.count(cands[i].key)) && fits(cands[i].info, channel))
				return true;
		return false;
	}

	/* m held */
	std::shared_ptr<Session> sessionOf(CFrontend *fe)
	{
		for (std::map<std::string, std::shared_ptr<Session> >::iterator it = sessions.begin(); it != sessions.end(); ++it)
			if (it->second->fe == fe)
				return it->second;
		return std::shared_ptr<Session>();
	}

	void stopStream(Session &s)
	{
		s.stop = true;
		if (s.sock >= 0)
			shutdown(s.sock, SHUT_RDWR);
		if (s.pump.joinable())
			s.pump.join();
		if (s.sock >= 0)
			close(s.sock);
		s.sock = -1;
		s.active = false;
	}

	/* CFEManager mutex held: remote tuners nothing holds any more */
	void releaseUnused(CFrontend *livefe, bool now)
	{
		std::vector<std::shared_ptr<Session> > drop;
		{
			std::lock_guard<std::mutex> l(m);
			for (std::map<std::string, std::shared_ptr<Session> >::iterator it = sessions.begin(); it != sessions.end();) {
				Session &s = *it->second;
				bool unused = !s.fe->Locked() && s.fe != livefe && !usedByPip(s.fe);
				/* a tuner that is gone does not come back by itself */
				bool gone = !s.active && lost.count(s.key);
				if ((unused && (now || secondsSince(s.since) > GRACE_SECONDS)) || (gone && !s.fe->Locked() && s.fe != livefe)) {
					drop.push_back(it->second);
					sessions.erase(it++);
				} else
					++it;
			}
		}
		for (size_t i = 0; i < drop.size(); i++) {
			stopStream(*drop[i]);
			drop[i]->fe->tuned = false;
			drop[i]->vt.closeIt();
			INFO("tunershare: remote tuner %s free", drop[i]->key.c_str());
		}
		if (!drop.empty())
			announce_now = true;
	}

	void markLost(const std::string &key)
	{
		std::lock_guard<std::mutex> l(m);
		lost[key] = Clock::now();
	}

	/* zapit's tune of a remote frontend: lease, then stream */
	bool tune(CFrontend *fe, const FrontendParameters &feparams, int32_t position, uint16_t onid, uint16_t tsid)
	{
		std::shared_ptr<Session> s;
		Peer peer;
		std::string token, name;
		{
			std::lock_guard<std::mutex> l(m);
			s = sessionOf(fe);
			if (!s)
				return false;
			std::map<std::string, Peer>::iterator p = peers.find(s->box);
			token = static_cast<const Json::Value &>(cfg)["boxes"][s->box].get("token", "").asString();
			if (p == peers.end() || !p->second.online() || token.empty()) {
				WARN("tunershare: %s not reachable", s->box_name.c_str());
				return false;
			}
			peer = p->second;
			name = selfName();
			s->since = Clock::now();
		}
		/* a retune: the old lease goes with its connection */
		stopStream(*s);
		{
			std::lock_guard<std::mutex> pl(s->pids_m);
			s->pids.clear();
		}
		Json::Value req, tp;
		if (!tpToJson(feparams, position, onid, tsid, tp))
			return false;
		req["from"] = self_id;
		req["name"] = name;
		req["v"] = peer.common();
		req["tuner"] = s->tuner;
		req["tp"] = tp;
		CHTTPTool http;
		std::vector<std::string> headers;
		headers.push_back("Authorization: Bearer " + token);
		std::string answer;
		std::string url = "http://" + peer.address + ":" + std::to_string(peer.api) + "/api/tunershare/lease";
		/* a positioner turns: the other box tunes before it answers */
		bool sent = http.sendRequest("POST", url, answer, compactJson(req), "application/json", headers, 3000, 40);
		long code = http.getLastHttpCode();
		Json::Value ans;
		if (!sent || code < 200 || code >= 300 || !parseJson(answer, ans) || ans.get("lease", "").asString().empty()) {
			Json::Value e;
			std::string why = !sent ? std::string("no answer") :
					  (parseJson(answer, e) && e.isObject() && e.isMember("message")) ? e["message"].asString() :
					  "HTTP " + std::to_string(code);
			WARN("tunershare: lease from %s: %s", peer.name.c_str(), why.c_str());
			if (code == 401) {
				char text[256];
				snprintf(text, sizeof(text), loc(LOCALE_TUNERSHARE_PAIRING_INVALID,
					 "Tuner sharing: the pairing with %s is no longer valid, please pair again"), peer.name.c_str());
				showOnTv(NeutrinoMessages::EVT_POPUP, text, 0);
			}
			markLost(s->key);
			return false;
		}
		std::string err;
		int fd = connectTo(peer.address, ans.get("stream", peer.stream).asInt(), 3000, err);
		if (fd < 0) {
			WARN("tunershare: stream from %s: %s", peer.name.c_str(), err.c_str());
			markLost(s->key);
			return false;
		}
		Json::Value st;
		st["lease"] = ans["lease"];
		st["key"] = ans["key"];
		std::string buf, line;
		if (!sendAll(fd, "STREAM " + compactJson(st) + "\n") || !readLine(fd, buf, line, 5000) || line.compare(0, 2, "OK") != 0) {
			close(fd);
			WARN("tunershare: stream from %s refused", peer.name.c_str());
			markLost(s->key);
			return false;
		}
		int rcv = 4 << 20;
		setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &rcv, sizeof(rcv));
		s->sock = fd;
		s->stop = false;
		s->active = true;
		s->pump = std::thread([this, s, buf] { pump(s, buf); });
		INFO("tunershare: tuner %d of %s (%s) on frontend %d", ans.get("tuner", s->tuner).asInt(), peer.name.c_str(),
		     peer.address.c_str(), s->vt.frontend());
		announce_now = true;
		return true;
	}

	void pump(std::shared_ptr<Session> s, std::string pending)
	{
		set_threadname("zap:tsharepump");
		std::vector<uint16_t> pids;
		{
			std::lock_guard<std::mutex> l(s->pids_m);
			pids = s->pids;
		}
		/* for a CI module on top of what the demuxes filter */
		unsigned ca_seen = ca_changes;
		ca_pids::CaIds caids;
		ca_pids::Pids ecm = ecmPids(*s, caids);
		ca_pids::CatReader cat(caids);
		bool ok = sendPids(*s, pids, ecm, cat.pids());
		std::vector<uint8_t> buf(pending.begin(), pending.end());
		std::vector<uint8_t> rx(128 * 1024);
		while (ok && !s->stop) {
			struct pollfd p[2] = { { s->vt.fd(), POLLPRI, 0 }, { s->sock, POLLIN, 0 } };
			int r = poll(p, 2, 500);
			if (r < 0 && errno == EINTR)
				continue;
			if (r < 0)
				break;
			if (ca_seen != ca_changes) {
				ca_seen = ca_changes;
				ca_pids::CaIds ids;
				ca_pids::Pids e = ecmPids(*s, ids);
				bool other = ids != caids;
				if (other) {
					caids = ids;
					cat = ca_pids::CatReader(caids);
				}
				if (other || e != ecm) {
					ecm = e;
					if (!sendPids(*s, pids, ecm, cat.pids()))
						break;
				}
			}
			if (p[0].revents & POLLPRI) {
				if (s->vt.message(pids)) {
					{
						std::lock_guard<std::mutex> l(s->pids_m);
						s->pids = pids;
					}
					if (!sendPids(*s, pids, ecm, cat.pids()))
						break;
				}
			}
			if (p[1].revents & (POLLIN | POLLHUP | POLLERR)) {
				ssize_t n = recv(s->sock, rx.data(), rx.size(), 0);
				if (n <= 0)
					break;
				buf.insert(buf.end(), rx.begin(), rx.begin() + n);
				/* whole packets, from a sync byte on */
				size_t start = 0;
				while (start < buf.size() && buf[start] != 0x47)
					start++;
				size_t whole = (buf.size() - start) / 188 * 188;
				if (whole && !s->vt.write(buf.data() + start, whole))
					break;
				if (whole && !ecm.empty() && cat.feed(buf.data() + start, whole) &&
				    !sendPids(*s, pids, ecm, cat.pids()))
					break;
				buf.erase(buf.begin(), buf.begin() + start + whole);
			}
		}
		s->active = false;
		if (s->stop)
			return;
		/* the other box ended it: took its tuner back or went away */
		INFO("tunershare: remote tuner %s: stream ended", s->key.c_str());
		s->fe->tuned = false;
		markLost(s->key);
		announce_now = true;
		/* recordings on it move to another tuner */
		if (g_RCInput)
			g_RCInput->postMsg(NeutrinoMessages::EVT_TUNERSHARE_LOST, (neutrino_msg_data_t)s->fe->getNumber(), false);
		if (CFEManager::getInstance()->getLiveFE() == s->fe && !CZapit::getInstance()->isStandby()) {
			char text[256];
			snprintf(text, sizeof(text), loc(LOCALE_TUNERSHARE_LOST, "Tuner sharing: %s took its tuner back"),
				 s->box_name.c_str());
			showOnTv(NeutrinoMessages::EVT_POPUP, text, 0);
			retryLive(CZapit::getInstance()->GetCurrentChannelID());
		}
	}

	/* live TV lost its remote tuner: zapped again now and every few seconds
	   (an own tuner or another remote one that becomes free) until a tuner
	   carries the channel or the channel, the mode or the box changes */
	std::atomic<bool> live_retry;

	void retryLive(t_channel_id chid)
	{
		if (live_retry.exchange(true))
			return;
		std::thread([this, chid] {
			set_threadname("zap:tsharelive");
			for (;;) {
				{
					CZapitClient zc;
					zc.zapTo_serviceID_NOWAIT(chid);
				}
				for (int i = 0; i < LIVE_RETRY_SECONDS * 2 && !quit; i++)
					usleep(500 * 1000);
				CZapit *z = CZapit::getInstance();
				CZapitChannel *ch = CServiceManager::getInstance()->FindChannel(chid);
				if (quit || !ch || z->isStandby() || z->GetCurrentChannelID() != chid)
					break;
				CFrontend *fe = CFEManager::getInstance()->getLiveFE();
				if (fe && fe->tuned && fe->sameTsidOnid(ch->getTransponderId()))
					break;
				INFO("tunershare: live channel still without a tuner, zapping again");
			}
			live_retry = false;
		}).detach();
	}

	/* the ECM PIDs a CI module needs of this tuner's transponder, and the
	   CA systems of the modules (none without such PIDs) */
	ca_pids::Pids ecmPids(Session &s, ca_pids::CaIds &caids)
	{
		ca_pids::Pids out;
		std::lock_guard<std::mutex> l(ca_m);
		for (CTunerShare::CaPids::iterator it = ca_ecm.begin(); it != ca_ecm.end(); ++it)
			if (s.fe->sameTsidOnid(it->first))
				out.insert(it->second.begin(), it->second.end());
		if (out.empty())
			caids.clear();
		else
			caids = ca_caids;
		return out;
	}

	bool sendPids(Session &s, const std::vector<uint16_t> &pids, const ca_pids::Pids &ecm, const ca_pids::Pids &emm)
	{
		std::vector<uint16_t> all(pids);
		/* nothing filtered, nothing watched: the module needs nothing */
		if (!pids.empty() && !ecm.empty()) {
			ca_pids::Pids more(ecm);
			more.insert(ca_pids::CAT_PID);
			more.insert(emm.begin(), emm.end());
			for (ca_pids::Pids::iterator it = more.begin(); it != more.end(); ++it)
				if (std::find(pids.begin(), pids.end(), *it) == pids.end())
					all.push_back(*it);
		}
		std::string line = "PIDS";
		for (size_t i = 0; i < all.size(); i++)
			line += " " + std::to_string(all[i]);
		return sendAll(s.sock, line + "\n");
	}

	/* --------------------------------------------- client: pairing */

	bool peerOf(const std::string &id, Peer &out)
	{
		std::lock_guard<std::mutex> l(m);
		std::map<std::string, Peer>::iterator it = peers.find(id);
		if (it == peers.end() || !it->second.online())
			return false;
		out = it->second;
		return true;
	}
};

/* ---------------------------------------------------------------- public */

CTunerShare *CTunerShare::getInstance()
{
	static CTunerShare *instance = NULL;
	if (!instance)
		instance = new CTunerShare();
	return instance;
}

CTunerShare::CTunerShare() : d(new TunerShareImpl)
{
}

CTunerShare::~CTunerShare()
{
	Stop();
	delete d;
}

void CTunerShare::Start()
{
	if (d->started)
		return;
	d->load();
	d->udp_fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	int on = 1;
	setsockopt(d->udp_fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
	setsockopt(d->udp_fd, SOL_SOCKET, SO_BROADCAST, &on, sizeof(on));
	struct sockaddr_in sa;
	memset(&sa, 0, sizeof(sa));
	sa.sin_family = AF_INET;
	sa.sin_port = htons(HEARTBEAT_PORT);
	sa.sin_addr.s_addr = htonl(INADDR_ANY);
	if (bind(d->udp_fd, (struct sockaddr *)&sa, sizeof(sa)) < 0)
		WARN("tunershare: udp port %d: %m", HEARTBEAT_PORT);
	d->listen_fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
	setsockopt(d->listen_fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
	sa.sin_port = htons(STREAM_PORT);
	if (bind(d->listen_fd, (struct sockaddr *)&sa, sizeof(sa)) < 0 || listen(d->listen_fd, 8) < 0)
		WARN("tunershare: tcp port %d: %m", STREAM_PORT);
	d->quit = false;
	d->started = true;
	d->hb_thread = std::thread([this] { d->heartbeatLoop(); });
	d->accept_thread = std::thread([this] { d->acceptLoop(); });
	INFO("tunershare: started, id %s, name %s, share %d, use %d", d->self_id.c_str(), d->selfName().c_str(),
	     d->shareOn(), d->useOn());
}

void CTunerShare::Stop()
{
	if (!d->started)
		return;
	d->quit = true;
	{
		std::lock_guard<std::mutex> l(d->m);
		for (std::map<std::string, std::shared_ptr<Lease> >::iterator it = d->leases.begin(); it != d->leases.end(); ++it) {
			it->second->stop = true;
			if (it->second->sock >= 0)
				shutdown(it->second->sock, SHUT_RDWR);
		}
	}
	if (d->hb_thread.joinable())
		d->hb_thread.join();
	if (d->accept_thread.joinable())
		d->accept_thread.join();
	for (int i = 0; i < 50 && d->connections > 0; i++)
		usleep(100000);
	std::map<std::string, std::shared_ptr<Session> > s;
	{
		std::lock_guard<std::mutex> l(d->m);
		s.swap(d->sessions);
	}
	for (std::map<std::string, std::shared_ptr<Session> >::iterator it = s.begin(); it != s.end(); ++it) {
		d->stopStream(*it->second);
		it->second->vt.closeIt();
	}
	close(d->udp_fd);
	close(d->listen_fd);
	d->udp_fd = d->listen_fd = -1;
	d->started = false;
}

bool CTunerShare::getShare()
{
	std::lock_guard<std::mutex> l(d->m);
	return d->shareOn();
}

void CTunerShare::setShare(bool on)
{
	std::lock_guard<std::mutex> l(d->m);
	d->cfg["share"] = on;
	d->save();
	d->announce_now = true;
}

bool CTunerShare::getUse()
{
	std::lock_guard<std::mutex> l(d->m);
	return d->useOn();
}

void CTunerShare::setUse(bool on)
{
	std::lock_guard<std::mutex> l(d->m);
	d->cfg["use"] = on;
	d->save();
}

std::string CTunerShare::getName()
{
	std::lock_guard<std::mutex> l(d->m);
	return d->selfName();
}

void CTunerShare::setName(const std::string &name)
{
	std::lock_guard<std::mutex> l(d->m);
	d->cfg["name"] = name.substr(0, 40);
	d->save();
	d->announce_now = true;
}

bool CTunerShare::getOffered(int fe_number)
{
	std::lock_guard<std::mutex> l(d->m);
	return d->offered(fe_number);
}

void CTunerShare::setOffered(int fe_number, bool on)
{
	std::lock_guard<std::mutex> l(d->m);
	d->cfg["offered"][std::to_string(fe_number)] = on;
	d->save();
	d->announce_now = true;
}

bool CTunerShare::lendOnly()
{
	return LEND_ONLY;
}

bool CTunerShare::haveVTuners()
{
	return haveVTunerDevices();
}

std::vector<CTunerShare::Box> CTunerShare::getBoxes()
{
	std::vector<Box> out;
	std::lock_guard<std::mutex> l(d->m);
	std::set<std::string> ids;
	for (std::map<std::string, Peer>::iterator it = d->peers.begin(); it != d->peers.end(); ++it)
		ids.insert(it->first);
	const Json::Value &boxes = static_cast<const Json::Value &>(d->cfg)["boxes"];
	Json::Value::Members mem = boxes.getMemberNames();
	for (size_t i = 0; i < mem.size(); i++)
		ids.insert(mem[i]);
	const Json::Value &clients = static_cast<const Json::Value &>(d->cfg)["clients"];
	mem = clients.getMemberNames();
	for (size_t i = 0; i < mem.size(); i++)
		ids.insert(mem[i]);
	for (std::set<std::string>::iterator id = ids.begin(); id != ids.end(); ++id) {
		Box b;
		const Json::Value &c = boxes[*id];
		std::map<std::string, Peer>::iterator p = d->peers.find(*id);
		b.id = *id;
		b.paired = !c.get("token", "").asString().empty();
		b.client = clients.isMember(*id);
		b.use = c.get("use", true).asBool();
		b.online = p != d->peers.end() && p->second.online();
		b.share = b.online && p->second.share;
		b.compatible = p == d->peers.end() || p->second.compatible();
		b.update_self = !b.compatible && p->second.selfOlder();
		if (p != d->peers.end()) {
			b.name = p->second.name;
			b.model = p->second.model;
			b.version = p->second.version;
			b.system = p->second.system;
			b.address = p->second.address;
			for (Json::Value::ArrayIndex i = 0; i < p->second.tuners.size(); i++) {
				const Json::Value &t = p->second.tuners[i];
				Tuner tu;
				tu.number = t.get("tuner", -1).asInt();
				tu.name = t.get("name", "").asString();
				for (Json::Value::ArrayIndex k = 0; k < t["types"].size(); k++)
					tu.types.push_back(t["types"][k].asString());
				for (Json::Value::ArrayIndex k = 0; k < t["satellites"].size(); k++)
					tu.satellites.push_back(t["satellites"][k].asInt());
				tu.free = t.get("free", false).asBool();
				b.tuners.push_back(tu);
			}
		} else {
			const Json::Value &cl = clients[*id];
			b.name = c.get("name", cl.get("name", *id)).asString();
			b.system = c.get("system", cl.get("system", "")).asString();
			b.address = c.get("address", cl.get("address", "")).asString();
		}
		if (!b.online && !b.paired && !b.client)
			continue;
		if (!b.online)
			b.running = d->runningAt(*id, b.address);
		out.push_back(b);
	}
	return out;
}

bool CTunerShare::requestPairing(const std::string &box_id, std::string &error)
{
	Peer p;
	if (!d->peerOf(box_id, p)) {
		error = "box not reachable";
		return false;
	}
	if (!p.compatible()) {
		error = "the box speaks another protocol";
		return false;
	}
	Json::Value j, ans;
	j["id"] = d->self_id;
	j["name"] = getName();
	return request(p.address, p.stream, "PAIR " + compactJson(j), ans, error);
}

bool CTunerShare::completePairing(const std::string &box_id, const std::string &pin, std::string &error)
{
	Peer p;
	if (!d->peerOf(box_id, p)) {
		error = "box not reachable";
		return false;
	}
	Json::Value j, ans;
	j["id"] = d->self_id;
	j["name"] = getName();
	j["pin"] = pin;
	if (!request(p.address, p.stream, "PIN " + compactJson(j), ans, error))
		return false;
	std::string token = ans.get("token", "").asString();
	if (token.empty()) {
		error = "no credential in the answer";
		return false;
	}
	std::lock_guard<std::mutex> l(d->m);
	Json::Value &b = d->cfg["boxes"][box_id];
	b["name"] = ans.get("name", p.name).asString();
	b["token"] = token;
	b["use"] = true;
	d->refreshSaved("boxes", p);
	d->lost.erase(box_id);
	d->save();
	INFO("tunershare: paired with %s", p.name.c_str());
	return true;
}

void CTunerShare::unpair(const std::string &box_id)
{
	std::lock_guard<std::mutex> l(d->m);
	d->cfg["boxes"].removeMember(box_id);
	d->save();
}

void CTunerShare::setBoxUse(const std::string &box_id, bool on)
{
	std::lock_guard<std::mutex> l(d->m);
	d->cfg["boxes"][box_id]["use"] = on;
	d->save();
}

std::vector<CTunerShare::Client> CTunerShare::getClients()
{
	std::vector<Client> out;
	std::lock_guard<std::mutex> l(d->m);
	const Json::Value &c = static_cast<const Json::Value &>(d->cfg)["clients"];
	Json::Value::Members mem = c.getMemberNames();
	for (size_t i = 0; i < mem.size(); i++) {
		Client cl;
		cl.id = mem[i];
		cl.name = c[mem[i]].get("name", mem[i]).asString();
		cl.address = c[mem[i]].get("address", "").asString();
		cl.system = c[mem[i]].get("system", "").asString();
		std::map<std::string, Peer>::iterator p = d->peers.find(cl.id);
		cl.online = p != d->peers.end() && p->second.online();
		for (std::map<std::string, std::shared_ptr<Lease> >::iterator it = d->leases.begin(); it != d->leases.end(); ++it)
			if (it->second->from == cl.id && it->second->fe)
				cl.tuners.push_back(it->second->fe->getNumber());
		out.push_back(cl);
	}
	return out;
}

void CTunerShare::revokeClient(const std::string &client_id)
{
	std::lock_guard<std::mutex> l(d->m);
	d->cfg["clients"].removeMember(client_id);
	d->save();
	/* its leases end with their connections */
	for (std::map<std::string, std::shared_ptr<Lease> >::iterator it = d->leases.begin(); it != d->leases.end(); ++it)
		if (it->second->from == client_id) {
			it->second->stop = true;
			if (it->second->sock >= 0)
				shutdown(it->second->sock, SHUT_RDWR);
		}
}

std::vector<CTunerShare::Remote> CTunerShare::getRemotes()
{
	std::vector<Remote> out;
	std::lock_guard<std::mutex> l(d->m);
	for (std::map<std::string, std::shared_ptr<Session> >::iterator it = d->sessions.begin(); it != d->sessions.end(); ++it) {
		Remote r;
		r.key = it->first;
		r.box_name = it->second->box_name;
		r.frontend = it->second->vt.frontend();
		r.active = it->second->active;
		out.push_back(r);
	}
	return out;
}

bool CTunerShare::isLent(CFrontend *fe)
{
	if (!d->started)
		return false;
	std::lock_guard<std::mutex> l(d->m);
	return d->lent.count(fe) > 0;
}

void CTunerShare::reclaim(CFrontend *fe)
{
	std::shared_ptr<Lease> le;
	{
		std::lock_guard<std::mutex> l(d->m);
		std::map<CFrontend *, std::shared_ptr<Lease> >::iterator it = d->lent.find(fe);
		if (it == d->lent.end())
			return;
		le = it->second;
		le->stop = true;
		le->reclaimed = true;
		if (le->sock >= 0)
			shutdown(le->sock, SHUT_RDWR);
	}
	INFO("tunershare: taking tuner %d back from %s", fe->getNumber(), le->from_name.c_str());
	/* not yet streaming and not tuning: nothing else ends it */
	bool idle;
	{
		std::lock_guard<std::mutex> l(d->m);
		idle = !le->claimed && !le->tuning;
	}
	if (idle)
		d->endLease(le);
	/* the stream or the tuning ends it; neither waits for the frontend
	   manager's mutex the caller holds */
	for (int i = 0; i < 100; i++) {
		{
			std::lock_guard<std::mutex> l(d->m);
			if (!d->lent.count(fe))
				return;
		}
		usleep(50000);
	}
	WARN("tunershare: tuner %d not back in time", fe->getNumber());
	std::lock_guard<std::mutex> l(d->m);
	d->lent.erase(fe);
}

CFrontend *CTunerShare::allocateRemote(CZapitChannel *channel, CFrontend *livefe, bool forrecord)
{
	if (!d->started)
		return NULL;
	return d->allocateRemote(channel, livefe, forrecord);
}

bool CTunerShare::canTuneRemote(CZapitChannel *channel)
{
	if (!d->started)
		return false;
	return d->canTuneRemote(channel);
}

CFrontend *CTunerShare::remoteFor(uint64_t transponder_id)
{
	std::lock_guard<std::mutex> l(d->m);
	for (std::map<std::string, std::shared_ptr<Session> >::iterator it = d->sessions.begin(); it != d->sessions.end(); ++it)
		if (it->second->active && it->second->fe->tuned && it->second->fe->sameTsidOnid(transponder_id))
			return it->second->fe;
	return NULL;
}

void CTunerShare::releaseUnused(CFrontend *livefe)
{
	if (!d->started)
		return;
	d->releaseUnused(livefe, false);
}

void CTunerShare::setCaPids(const ca_pids::CaIds &caids, const CaPids &ecm)
{
	std::lock_guard<std::mutex> l(d->ca_m);
	if (caids == d->ca_caids && ecm == d->ca_ecm)
		return;
	d->ca_caids = caids;
	d->ca_ecm = ecm;
	d->ca_changes++;
}

void CTunerShare::changed()
{
	d->announce_now = true;
}

bool CTunerShare::tune(CFrontend *fe, const FrontendParameters &feparams, int32_t satellite_position, uint16_t onid,
		       uint16_t tsid)
{
	if (!d->started)
		return false;
	return d->tune(fe, feparams, satellite_position, onid, tsid);
}

bool CTunerShare::remoteActive(CFrontend *fe)
{
	std::lock_guard<std::mutex> l(d->m);
	std::shared_ptr<Session> s = d->sessionOf(fe);
	return s && s->active;
}

std::string CTunerShare::remoteBoxName(CFrontend *fe)
{
	std::lock_guard<std::mutex> l(d->m);
	std::shared_ptr<Session> s = d->sessionOf(fe);
	return s ? s->box_name : std::string();
}
