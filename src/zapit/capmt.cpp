/*
 * (C) 2002 by Andreas Oberritter <obi@tuxbox.org>,
 *             thegoodguy         <thegoodguy@berlios.de>
 *
 * Copyright (C) 2011-2012 CoolStream International Ltd
 * Copyright (C) 2012-2014 Stefan Seyfried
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
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 *
 */

#include <stdio.h>
/* zapit */
#include "capmt.h"
#include "tunershare.h"
#include "settings.h" /* CAMD_UDS_NAME         */
#include "getservices.h"
#include "femanager.h"
#include "zapit.h"
#include "debug.h"

#include <ca_hal.h>

#include <dvbsi++/program_map_section.h>
#include <dvbsi++/ca_program_map_section.h>

#ifdef HAVE_SOFTCSA
#include "dvbapi_client.h"
#include <driver/softcsa/softcsa_config.h>
#include <driver/softcsa/softcsa_manager.h>
#include <system/helpers.h> /* getpidof */

/* CDvbApiClient singleton, initialized from zapit.cpp */
static CDvbApiClient *dvbapi_client = NULL;

bool oscam_family_running()
{
	/* Detect the running CA daemon by process name; only these speak
	 * DVBAPI v3. Process detection avoids sending anything to an
	 * incompatible daemon. */
	static const char *family[] = { "oscam", "ncam", "doscam", "osmod" };
	for (size_t i = 0; i < sizeof(family) / sizeof(family[0]); i++) {
		if (getpidof(family[i]) > 0)
			return true;
	}
	return false;
}

void CCamManager_SetDvbApiClient(CDvbApiClient *client)
{
	dvbapi_client = client;
}
#endif

/* Once dvbapi_client has done the v3 handshake, oscam treats EVERY UDS
 * connection on /tmp/camd.socket as v3 (proto_version is a global,
 * re-assigned per poll-cycle in oscam's pfd2 setup). Legacy CCam sends
 * over CBasicClient have no 0xa5 marker and trigger oscam's
 * "malformed (no start)" path, desyncing that connection's reader.
 * Skip the four legacy CCam UDS call sites when dvbapi_client owns
 * oscam-side capmt; the hardware CI-CAM path via cCA::SendCAPMT is
 * unaffected. Defined unconditionally so non-SoftCSA boxes (Coolstream)
 * still see the symbol; returns false there. */
static inline bool dvbapi_owns_uds()
{
#ifdef HAVE_SOFTCSA
	/* Falls back to the classic sends as soon as a v3-capable daemon is
	 * no longer running. */
	return dvbapi_client && dvbapi_client->isConnected() && oscam_family_running();
#else
	return false;
#endif
}

#ifdef HAVE_SOFTCSA
/* Tap PID set for a SoftCSA session. LIVE/PIP need only what the HW
 * decoder consumes (video, every audio track, pcr, pmt). STREAM/RECORD
 * also need PAT, TDT, teletext and DVB subs so the descrambled stream
 * is byte-equivalent to the FTA path and clients can enumerate the
 * program.
 *
 * Centralised here: capmt::SetMode is the only path that runs on both
 * initial register and PMT-update force_update, so live, PiP, record,
 * and stream all get correct PID coverage without each hooking PMT
 * update events. */
static void softcsaAddSessionPids(uint32_t session_id, CZapitChannel *channel,
                                  SoftCSASessionType stype)
{
	if (channel->getVideoPid())
		CSoftCSAManager::getInstance()->addPid(session_id, channel->getVideoPid());
	for (unsigned char ai = 0; ai < channel->getAudioChannelCount(); ai++) {
		CZapitAudioChannel *ac = channel->getAudioChannel(ai);
		if (ac && ac->pid)
			CSoftCSAManager::getInstance()->addPid(session_id, ac->pid);
	}
	if (channel->getPcrPid() && channel->getPcrPid() != channel->getVideoPid())
		CSoftCSAManager::getInstance()->addPid(session_id, channel->getPcrPid());
	if (channel->getPmtPid())
		CSoftCSAManager::getInstance()->addPid(session_id, channel->getPmtPid());

	if (stype == SOFTCSA_SESSION_STREAM || stype == SOFTCSA_SESSION_RECORD) {
		CSoftCSAManager::getInstance()->addPid(session_id, 0x0000);  /* PAT */
		CSoftCSAManager::getInstance()->addPid(session_id, 0x0014);  /* TDT */
		if (channel->getTeletextPid())
			CSoftCSAManager::getInstance()->addPid(session_id, channel->getTeletextPid());
		for (int i = 0; i < (int)channel->getSubtitleCount(); i++) {
			CZapitAbsSub *s = channel->getChannelSub(i);
			if (s && s->thisSubType == CZapitAbsSub::DVB) {
				CZapitDVBSub *sd = reinterpret_cast<CZapitDVBSub*>(s);
				CSoftCSAManager::getInstance()->addPid(session_id, sd->pId);
			}
		}
	}
}
#endif

//#define DEBUG_CAPMT

CCam::CCam()
{
	camask = 0;
	demuxes = new int[MAX_DMX_UNITS];
	for(unsigned i = 0; i < MAX_DMX_UNITS; i++)
		demuxes[i] = 0;
	source_demux = -1;
	calen = 0;
}

CCam::~CCam()
{
	delete []demuxes;
}

unsigned char CCam::getVersion(void) const
{
	return 0x9F;
}

const char *CCam::getSocketName(void) const
{
	return CAMD_UDS_NAME;
}

bool CCam::sendMessage(const char * const data, const size_t length, bool update)
{
	/* send_data return false without trying, if no opened connection */
	if(update) {
		if(!send_data(data, length)) {
			if (!open_connection())
				return false;
			return send_data(data, length);
		}
		return true;
	}

	close_connection();

	if(!data || !length) {
		camask = 1;
		return false;
	}
	if (!open_connection())
		return false;

	return send_data(data, length);
}

bool CCam::makeCaPmt(CZapitChannel * channel, bool add_private, uint8_t list, const CaIdVector &caids, uint8_t cmd_id)
{
        int len;
        unsigned char * buffer = channel->getRawPmt(len);

	DBG("cam %p source %d camask %d list %02x buffer\n", this, source_demux, camask, list);

	if(!buffer)
		return false;

	ProgramMapSection pmt(buffer);
	CaProgramMapSection capmt(&pmt, list, cmd_id, caids);

	if (add_private) {
		uint8_t tmp[10];
		tmp[0] = 0x84;
		tmp[1] = 0x02;
		tmp[2] = channel->getPmtPid() >> 8;
		tmp[3] = channel->getPmtPid() & 0xFF;
		capmt.injectDescriptor(tmp, false);

		tmp[0] = 0x82;
		tmp[1] = 0x02;
		tmp[2] = camask;
		tmp[3] = source_demux;
		capmt.injectDescriptor(tmp, false);

		memset(tmp, 0, sizeof(tmp));
		tmp[0] = 0x81;
		tmp[1] = 0x08;
		tmp[2] = channel->getSatellitePosition() >> 8;
		tmp[3] = channel->getSatellitePosition() & 0xFF;
		tmp[4] = channel->getFreqId() >> 8;
		tmp[5] = channel->getFreqId() & 0xFF;
		tmp[6] = channel->getTransportStreamId() >> 8;
		tmp[7] = channel->getTransportStreamId() & 0xFF;
		tmp[8] = channel->getOriginalNetworkId() >> 8;
		tmp[9] = channel->getOriginalNetworkId() & 0xFF;

		capmt.injectDescriptor(tmp, false);

#ifdef HAVE_SOFTCSA
		/* v3 descriptors only for a v3-capable daemon; otherwise the
		 * capmt stays byte-identical to a build without software
		 * descrambling. */
		if (oscam_family_running()) {
			/* DVBAPI v3 descriptors */
			tmp[0] = 0x83; /* adapter device */
			tmp[1] = 0x01;
			tmp[2] = 0x00; /* adapter_index */
			capmt.injectDescriptor(tmp, false);

			tmp[0] = 0x86; /* demux device */
			tmp[1] = 0x01;
			tmp[2] = (source_demux >= 0) ? (uint8_t)source_demux : 0x00;
			capmt.injectDescriptor(tmp, false);
		}
#endif
	}

	calen = capmt.writeToBuffer(cabuf);
#ifdef DEBUG_CAPMT
	printf("CAPMT: ");
	for(int i = 0; i < calen; i++)
		printf("%02X ", cabuf[i]);
	printf("\n");
#endif
	return true;
}

bool CCam::setCaPmt(bool update)
{
	return sendMessage((char *)cabuf, calen, update);
}

#if HAVE_CST_HARDWARE
bool CCam::sendCaPmt(uint64_t tpid, uint8_t *rawpmt, int rawlen, uint8_t type)
{
	return cCA::GetInstance()->SendCAPMT(tpid, source_demux, camask,
			rawpmt ? cabuf : NULL, rawpmt ? calen : 0, rawpmt, rawpmt ? rawlen : 0, (CA_SLOT_TYPE) type);
}
#else
bool CCam::sendCaPmt(uint64_t tpid, uint8_t *rawpmt, int rawlen, uint8_t type, unsigned char scrambled, casys_map_t camap, int mode, bool enable)
{
	return cCA::GetInstance()->SendCAPMT(tpid, source_demux, camask,
			rawpmt ? cabuf : NULL, rawpmt ? calen : 0, rawpmt, rawpmt ? rawlen : 0, (CA_SLOT_TYPE) type, scrambled, camap, mode, enable);
}
#endif

int CCam::makeMask(int demux, bool add)
{
	int mask = 0;

	if(add)
		demuxes[demux]++;
	else if(demuxes[demux] > 0)
		demuxes[demux]--;

	for(unsigned i = 0; i < MAX_DMX_UNITS; i++) {
		if(demuxes[i] > 0)
			mask |= 1 << i;
	}
	//DBG("demuxes %d:%d:%d:%d old mask %d new mask %d", demuxes[0], demuxes[1], demuxes[2], demuxes[3], camask, mask);
	return mask;
}

CCamManager * CCamManager::manager = NULL;

CCamManager::CCamManager()
{
	channel_map.clear();
	tunerno = -1;
	filter_channels = false;
	useCI = false;
	rmode = false;
	mp = false;
}

CCamManager::~CCamManager()
{
	for(cammap_iterator_t it = channel_map.begin(); it != channel_map.end(); it++)
		delete it->second;
	channel_map.clear();
}

CCamManager * CCamManager::getInstance(void)
{
	if(manager == NULL)
		manager = new CCamManager();

	return manager;
}

void CCamManager::StopCam(t_channel_id channel_id, CCam *cam)
{
	if (!dvbapi_owns_uds())
		cam->sendMessage(NULL, 0, false);
	cam->sendCaPmt(channel_id, NULL, 0, CA_SLOT_TYPE_ALL);
	channel_map.erase(channel_id);
	delete cam;
}

#ifdef DYNAMIC_DEMUX
/* The CA side names a demux device: OSCam reads the ECMs off it and the
   CI is routed from its tuner. A cDemux unit of the pool is only a label;
   the HAL opens the device of the frontend the unit's source names, so
   the device is that frontend's number, not the unit's. */
static int demuxDevice(int unit, CFrontend *frontend)
{
	if (unit > 0)
		return cDemux::GetSource(unit);
	return frontend ? frontend->getNumber() : cDemux::GetSource(0);
}
#endif

/* the PiP (0..2) showing the channel: its decoder for SoftCSA */
static inline int pipIndex(CZapitChannel *channel)
{
#if defined(DYNAMIC_DEMUX) && ENABLE_PIP
	for (int i = 0; i < 3; i++)
		if (CZapit::getInstance()->GetPipChannelID(i) == channel->getChannelID())
			return i;
	return 0;
#elif defined(ENABLE_PIP)
	/* fixed scheme: PiP n reads demux unit n + 1 */
	return channel->getPipDemux() - 1;
#else
	(void) channel;
	return 0;
#endif
}

bool CCamManager::SetMode(t_channel_id channel_id, enum runmode mode, bool start, bool force_update)
{
	useCI = false;
	if (IS_WEBCHAN(channel_id))
		return false;

	CCam * cam;
	int oldmask, newmask;
	int demux = DEMUX_SOURCE_0;
	int source = DEMUX_SOURCE_0;

	CZapitChannel * channel = CServiceManager::getInstance()->FindChannel(channel_id);

	OpenThreads::ScopedLock<OpenThreads::Mutex> m_lock(mutex);

	cammap_iterator_t it = channel_map.find(channel_id);
	if (it != channel_map.end()) {
		cam = it->second;
	} else if(start) {
		cam = new CCam();
		channel_map.insert(std::pair<t_channel_id, CCam*>(channel_id, cam));
	} else {
		return false;
	}
	if (channel == NULL) {
		printf("CCamManager: channel %" PRIx64 " not found\n", channel_id);
		StopCam(channel_id, cam);
		return false;
	}

	/* A channel held more than once - two recordings of it, or a recording
	 * and a stream - is one mode and one demux between them, and the cam is
	 * one. The one that stops first leaves it alone for the others, which is
	 * what an overlapping pair of timers on one channel needs: without this
	 * the first of them to end takes the keys away from the second, which
	 * goes on writing a picture it cannot descramble. */
	if (start) {
		/* an update (new pmt, pids of a recording) is no new holder */
		if (!force_update)
			usecount[channel_id][mode]++;
	} else if (usecount[channel_id][mode] == 0) {
		/* A stop without its start: live tv that never started (standby,
		 * where a recording zaps the live channel), or live tv stopped
		 * twice (StopPlayBack, then the zap). The demux counts of the cam
		 * belong to the other modes then: counting one of them down takes
		 * the keys from a recording of the channel. */
		INFO("channel %" PRIx64 " mode %d not started, nothing to stop",
				channel_id, mode);
		return true;
	} else if (--usecount[channel_id][mode] > 0)
	{
		INFO("channel %" PRIx64 " mode %d still held, leaving cam alone",
				channel_id, mode);
		return true;
	}
	//INFO("channel %llx [%s] mode %d %s update %d", channel_id, channel->getName().c_str(), mode, start ? "START" : "STOP", force_update);

	/* FIXME until proper demux management */
#if HAVE_ARM_HARDWARE || HAVE_MIPS_HARDWARE
	CFrontend *frontend = CFEManager::getInstance()->getLockedFrontend(channel);
	if (!frontend)
		frontend = CFEManager::getInstance()->getFrontend(channel);
	/* a channel on a tuner of another box: its virtual frontend */
	if (!frontend || !frontend->tuned || !frontend->sameTsidOnid(channel->getTransponderId())) {
		CFrontend *rfe = CTunerShare::getInstance()->remoteFor(channel->getTransponderId());
		if (rfe)
			frontend = rfe;
	}
#endif
	switch (mode) {
		case PLAY:
#if HAVE_CST_HARDWARE
			source = DEMUX_SOURCE_0;
			demux = LIVE_DEMUX;
#else
			source = cDemux::GetSource(0);
			demux = cDemux::GetSource(0);
//			INFO("PLAY: fe_num %d dmx_src %d", frontend ? frontend->getNumber() : -1, cDemux::GetSource(0));
#endif
			INFO("PLAY: fe_num %d dmx_src %d", source, demux);
			break;
		case STREAM:
#if HAVE_ARM_HARDWARE || HAVE_MIPS_HARDWARE
//			INFO("STREAM(%d): fe_num %d stream_dmx %d", mode, frontend ? frontend->getNumber() : -1, channel->getStreamDemux());
#ifdef DYNAMIC_DEMUX
			source = demuxDevice(channel->getStreamDemux(), frontend);
			demux = source;
#else
			if(frontend)
				source = frontend->getNumber();
			demux = source;
#endif // DYNAMIC_DEMUX
#else // HAVE_ARM_HARDWARE || HAVE_MIPS_HARDWARE
			source = channel->getStreamDemux();
			demux = channel->getStreamDemux();
#endif
			INFO("STREAM(%d): fe_num %d stream_dmx %d", mode, source, demux);
			break;
		case RECORD:
#if HAVE_ARM_HARDWARE || HAVE_MIPS_HARDWARE
//			INFO("RECORD(%d): fe_num %d rec_dmx %d", mode, frontend ? frontend->getNumber() : -1, channel->getRecordDemux());
#ifdef DYNAMIC_DEMUX
			source = demuxDevice(channel->getRecordDemux(), frontend);
			demux = source;
#else
			if (frontend)
				source = frontend->getNumber();
			demux = source;
#endif // DYNAMIC_DEMUX
#else // HAVE_ARM_HARDWARE || HAVE_MIPS_HARDWARE
			source = channel->getRecordDemux();
			demux = channel->getRecordDemux();
#endif
			INFO("RECORD(%d): fe_num %d rec_dmx %d", mode, source, demux);
			break;
		case PIP:
#if ENABLE_PIP
#if HAVE_ARM_HARDWARE || HAVE_MIPS_HARDWARE
#ifdef DYNAMIC_DEMUX
			source = demuxDevice(channel->getPipDemux(), frontend);
			demux = source;
#else
			if (frontend)
			{
				if (frontend->sameTsidOnid(channel->getTransponderId()))
					source = frontend->getNumber();
				else
					source = frontend->getNumber() + 1;
			}
			demux = source;
#endif // DYNAMIC_DEMUX
#else
			source = channel->getRecordDemux();
			demux = channel->getPipDemux();
#endif // HAVE_ARM_HARDWARE || HAVE_MIPS_HARDWARE
			INFO("PIP: fe_num %d dmx_src %d", source, demux);
#endif // ENABLE_PIP
			break;
	}

	/* The stop counts down the demux its start counted up. Worked out again
	 * it can be another one: a recording on a tuner of another box that
	 * stops after live tv took an own tuner on the same transponder gives
	 * the live demux, which then loses its count while the remote one
	 * keeps it for good - and with it the cam and its source. */
	std::map<int, int> &started = modedemux[channel_id];
	if (start) {
		if (!force_update && usecount[channel_id][mode] == 1)
			started[mode] = demux;
	} else if (started.count(mode)) {
		demux = started[mode];
#if HAVE_ARM_HARDWARE || HAVE_MIPS_HARDWARE
		if (mode != PLAY)
			source = demux;
#endif
		started.erase(mode);
	}
	if (started.empty())
		modedemux.erase(channel_id);

	oldmask = cam->getCaMask();
	/* a second holder of a mode is counted in usecount, not on the demux:
	 * its stop never reaches makeMask() */
	if (force_update || (start && usecount[channel_id][mode] > 1))
		newmask = oldmask;
	else
		newmask = cam->makeMask(demux, start);

	/* the demux of this mode, for what is about this mode alone */
	int mode_source = source;

	/* The ecm is read on the demux of the cam's source: kept while that
	 * demux still has a user, else one that has (the source of a stopped
	 * recording on a remote tuner would point all later starts of the
	 * channel at a demux nothing feeds). */
	int csource = cam->getSource();
	if (oldmask && (newmask & (1 << csource)))
		source = csource;
	else if (newmask && !(newmask & (1 << source))) {
		for (int i = 0; i < MAX_DMX_UNITS; i++) {
			if (newmask & (1 << i)) {
				source = i;
				break;
			}
		}
	}

	INFO("channel %" PRIx64 " [%s] mode %d %s src %d mask %d -> %d update %d rmode %d mp %d", channel_id, channel->getName().c_str(),
			mode, start ? "START" : "STOP", source, oldmask, newmask, force_update, rmode, mp);

	//INFO("source %d old mask %d new mask %d force update %s", source, oldmask, newmask, force_update ? "yes" : "no");

#if ! HAVE_CST_HARDWARE
	/* stop decoding if record stops unless it's the live channel. TODO:PIP? */
	/* all the modes: RECORD, STREAM, PIP except PLAY now stopping here !! */
	if (mode && start == false && mode_source != cDemux::GetSource(0)) {
		INFO("MODE not PLAY:(%d) start=false, src %d getsrc %d", mode, mode_source, cDemux::GetSource(0));
		/* Possibly beware stopping cam in case of overlapping timers on same channel */
		if (newmask != oldmask)
		{
			if (!dvbapi_owns_uds())
				cam->sendMessage(NULL, 0, false);
		}
		/* clean up channel_map with stopped record/stream/pip services NOT live-tv */
		it = channel_map.find(channel_id);
		if (it != channel_map.end() && newmask != 0 && it->second != cam)
		{
			delete it->second;
			channel_map.erase(channel_id);
		}
	}
#endif

	if((oldmask != newmask) || force_update) {
		cam->setCaMask(newmask);
		cam->setSource(source);
		if(newmask != 0 && (!filter_channels || !channel->bUseCI)) {
			INFO("\033[33m socket only\033[0m");
			uint8_t softcsa_list = (channel_map.size() > 1) ? CCam::CAPMT_ADD : CCam::CAPMT_ONLY;
			cam->makeCaPmt(channel, true, softcsa_list);
#ifdef HAVE_SOFTCSA
			/* Every scrambled non-CI channel is registered with oscam
			 * via dvbapi v3. The runtime config only decides whether
			 * the local SoftCSA engine runs (passive=false) or lies
			 * dormant (passive=true). This keeps oscam's slot
			 * bookkeeping consistent regardless of feature activation. */
			if (start && channel->scrambled && !channel->bUseCI
			    && (mode == PLAY || mode == RECORD || mode == PIP || mode == STREAM)
			    && dvbapi_client && dvbapi_client->ensureConnected()) {
				bool softcsa_passive = (CSoftCSAConfig::getInstance()->decide(channel)
				                        == CSoftCSAConfig::DECISION_DENY);
				SoftCSASessionType stype = (mode == RECORD) ? SOFTCSA_SESSION_RECORD :
				                           (mode == STREAM) ? SOFTCSA_SESSION_STREAM :
				                           (mode == PIP) ? SOFTCSA_SESSION_PIP : SOFTCSA_SESSION_LIVE;

				/* 0x82 is a single descriptor byte, truncation is correct. */
				uint8_t reg_ca_mask = (uint8_t)cam->getCaMask();

				/* On drop+recreate the fresh CAPMT is treated as an
				 * update unless we explicitly tear the old session down
				 * first; without that, descrambling stays on stale slot
				 * state and never restarts. Sibling-guard: the stop is
				 * per-channel, so skip it when another session for this
				 * channel still holds the slot alive. */
				bool will_reuse = CSoftCSAManager::getInstance()->willReuseSession(
					channel->getChannelID(), stype, mode_source);
				bool skip_resubscribe = false;
				if (force_update && will_reuse) {
					printf("[softcsa] force_update no-op: session for channel %llx unchanged, skipping capmt resend\n",
					       (unsigned long long)channel->getChannelID());
					skip_resubscribe = true;
				} else if (!will_reuse) {
					if (CSoftCSAManager::getInstance()->hasAnyRunningSession(channel->getChannelID())) {
						printf("[softcsa] drop+recreate for channel %llx: sibling still active, skipping NOT_SELECTED\n",
						       (unsigned long long)channel->getChannelID());
					} else {
						uint32_t old_sid = CSoftCSAManager::getInstance()->getSessionId(
							channel->getChannelID(), stype);
						if (old_sid != 0) {
							int old_capmt_demux = CSoftCSAManager::getInstance()->getCapmtDemux(old_sid);
							uint8_t old_ca_mask = CSoftCSAManager::getInstance()->getCapmtCaMask(old_sid);
							sendDvbapiSessionStop(channel, old_sid, old_capmt_demux, old_ca_mask);
						}
					}
				}

				if (!skip_resubscribe) {
					uint32_t session_id = CSoftCSAManager::getInstance()->registerSession(
						channel->getChannelID(), stype,
						0, mode_source, reg_ca_mask, softcsa_passive);

					if (mode == PIP)
						CSoftCSAManager::getInstance()->setPipDevIndex(session_id, pipIndex(channel));

					/* Rebuild the CAPMT with the allocator-assigned
					 * demux unit so register, stop, and resubscribe all
					 * carry the same 0x86 byte. Otherwise the stop path's
					 * secondary slot-match by demux_index misses the
					 * register-time value and leaks subscriptions on the
					 * key server. */
					int capmt_demux = CSoftCSAManager::getInstance()->getCapmtDemux(session_id);
					if (capmt_demux < 0)
						capmt_demux = (mode_source >= 0) ? mode_source : 0;
					int saved_source = cam->getSource();
					cam->setSource(capmt_demux);
					cam->makeCaPmt(channel, true, softcsa_list);
					cam->setSource(saved_source);

					softcsaAddSessionPids(session_id, channel, stype);

					CSoftCSAManager::getInstance()->setDecoderPids(session_id,
						channel->getVideoPid(),
						channel->getAudioPid(),
						channel->getPcrPid());

					CSoftCSAManager::getInstance()->setDecoderTypes(session_id,
						channel->type,
						channel->getAudioChannel() ? channel->getAudioChannel()->audioChannelType : 0);

					if (!dvbapi_client->sendCaPmt(cam->getBuffer(), cam->getLength(),
					                              session_id))
						printf("[softcsa] sendCaPmt failed for channel %llx\n",
						       (unsigned long long)channel->getChannelID());
				}
			} else
#endif
			if (!dvbapi_owns_uds())
				cam->setCaPmt(true);
#if 0
			// CI
			CaIdVector caids;
			cCA::GetInstance()->GetCAIDS(caids);
			uint8_t list = CCam::CAPMT_ONLY;
			cam->makeCaPmt(channel, false, list, caids);
			int len;
			unsigned char * buffer = channel->getRawPmt(len);
#if HAVE_CST_HARDWARE
			cam->sendCaPmt(channel->getChannelID(), buffer, len, CA_SLOT_TYPE_CI);
#else
			cam->sendCaPmt(channel->getChannelID(), buffer, len, CA_SLOT_TYPE_CI, channel->scrambled, channel->camap, mode, start);
#endif
#endif
		}
	}

#if ! HAVE_CST_HARDWARE
	// CI
	if(oldmask == newmask) {
		INFO("\033[33m (oldmask == newmask)\033[0m");
#ifdef HAVE_SOFTCSA
		/* Same-channel fallback: mask unchanged because a subscription
		 * on this frontend already exists. Register the new mode in
		 * SoftCSA and -- if no LIVE session can share its keys -- send
		 * a fresh CAPMT to OSCam. force_update means the mask-change
		 * branch above already did this; skip to avoid a double-register. */
		if (start && channel->scrambled && !channel->bUseCI
		    && dvbapi_client && dvbapi_client->ensureConnected()
		    && !force_update) {
			bool softcsa_passive = (CSoftCSAConfig::getInstance()->decide(channel)
			                        == CSoftCSAConfig::DECISION_DENY);
			SoftCSASessionType stype = (mode == RECORD) ? SOFTCSA_SESSION_RECORD
			                         : (mode == STREAM) ? SOFTCSA_SESSION_STREAM
			                         : (mode == PIP)    ? SOFTCSA_SESSION_PIP
			                                            : SOFTCSA_SESSION_LIVE;

			uint8_t reg_ca_mask = (uint8_t)cam->getCaMask();
			uint32_t session_id = CSoftCSAManager::getInstance()->registerSession(
				channel->getChannelID(), stype,
				0 /* adapter */, mode_source, reg_ca_mask, softcsa_passive);

			if (mode == PIP)
				CSoftCSAManager::getInstance()->setPipDevIndex(session_id, pipIndex(channel));

			softcsaAddSessionPids(session_id, channel, stype);

			CSoftCSAManager::getInstance()->setDecoderPids(session_id,
				channel->getVideoPid(),
				channel->getAudioPid(),
				channel->getPcrPid());

			CSoftCSAManager::getInstance()->setDecoderTypes(session_id,
				channel->type,
				channel->getAudioChannel() ? channel->getAudioChannel()->audioChannelType : 0);

			/* No sibling to key-copy from: subscribe directly. Always
			 * CAPMT_ADD so an in-flight recording/stream on another SID
			 * survives even when channel_map only has this entry. */
			if (!CSoftCSAManager::getInstance()->hasAnyRunningSession(channel->getChannelID())) {
				int capmt_demux = CSoftCSAManager::getInstance()->getCapmtDemux(session_id);
				if (capmt_demux < 0)
					capmt_demux = (mode_source >= 0) ? mode_source : 0;
				int saved_source = cam->getSource();
				cam->setSource(capmt_demux);
				cam->makeCaPmt(channel, true, CCam::CAPMT_ADD);
				cam->setSource(saved_source);
				if (!dvbapi_client->sendCaPmt(cam->getBuffer(), cam->getLength(),
				                              session_id)) {
					const char *kind = (mode == RECORD) ? "record"
					                 : (mode == PIP)    ? "pip"
					                 : (mode == STREAM) ? "stream"
					                                    : "live";
					printf("[softcsa] sendCaPmt (%s-only) failed for channel %llx\n",
					       kind, (unsigned long long)channel->getChannelID());
					/* CAPMT never reached OSCam, no NOT_SELECTED needed. */
					CSoftCSAManager::getInstance()->stopSession(
						channel->getChannelID(), stype);
				}
			}
		}
#endif
		if (mode) {
			if(start) {
#if 0
				CaIdVector caids;
				cCA::GetInstance()->GetCAIDS(caids);
				uint8_t list = CCam::CAPMT_ONLY;
				cam->makeCaPmt(channel, false, list, caids);
				int len;
				unsigned char * buffer = channel->getRawPmt(len);
				cam->sendCaPmt(channel->getChannelID(), buffer, len, CA_SLOT_TYPE_CI, channel->scrambled, channel->camap, mode, start);
#endif
			} else {
				cam->sendCaPmt(channel->getChannelID(), NULL, 0, CA_SLOT_TYPE_CI, channel->scrambled, channel->camap, mode, start);
			}
		}
		else if (!start) {
			/* condition: STREAM or RECORD and LIVE-TV are running on the same channel
			 * now when zap to another channel, tell the CI here that former LIVE-TV has stopped */
			cam->sendCaPmt(channel->getChannelID(), NULL, 0, CA_SLOT_TYPE_CI, channel->scrambled, channel->camap, mode, start);
		}
	}
#endif

	if(newmask == 0) {
		INFO("\033[33m (newmask == 0)\033[0m");
		/* FIXME: back to live channel from playback dont parse pmt and call setCaPmt
		 * (see CMD_SB_LOCK / UNLOCK PLAYBACK */
		//channel->setRawPmt(NULL);//FIXME
#if HAVE_CST_HARDWARE
		StopCam(channel_id, cam);
#ifdef BOXMODEL_CST_HD2
		// hack for rezaping to the recording channel
		CZapitChannel * chan = CServiceManager::getInstance()->GetCurrentChannel();

		//if coming from movieplayer, disable hack
		if(!mp && chan && ( (!mode || (mode && !chan->scrambled)) && (!start && rmode)) ){
			INFO("\033[33m HACK: disabling TS\033[0m");
			cCA::GetInstance()->SetTS(CA_DVBCI_TS_INPUT_DISABLED);
		}
#endif
#else
		mp = false;

		/* don't use StopCam() here: ci-cam needs the real mode stop */
		cam->sendCaPmt(channel->getChannelID(), NULL, 0, CA_SLOT_TYPE_CI, channel->scrambled, channel->camap, mode, start);
		if (!dvbapi_owns_uds())
			cam->sendMessage(NULL, 0, false);
#ifdef HAVE_SOFTCSA
		/* Retain channel_map entry + cam while a SoftCSA RECORD/STREAM
		 * sibling on this channel still keeps OSCam descrambling. Without
		 * it, the next CAPMT for an unrelated channel goes out as
		 * CAPMT_ONLY (channel_map.size() == 1), which OSCam interprets
		 * as "replace the existing Demuxer's content" -- ending
		 * descrambling for the orphaned sibling on the same slot. The
		 * cam object stays alive; when the sibling later stops via the
		 * RECORD/STREAM teardown path, that branch erases the entry. */
		if (CSoftCSAManager::getInstance()->hasAnyRunningSession(channel_id)) {
			printf("[capmt] newmask==0 for channel %llx: SoftCSA sibling still active, retaining cam to preserve OSCam Demuxer\n",
			       (unsigned long long)channel_id);
		} else
#endif
		{
			channel_map.erase(channel_id);
			delete cam;
		}
#endif
	}

	// CI
	if (mode && !start) {
		INFO("\033[33m (mode && !start) do we really need this?\033[0m");
	}

		CaIdVector caids;
		cCA::GetInstance()->GetCAIDS(caids);
		//uint8_t list = CCam::CAPMT_FIRST;
		uint8_t list = CCam::CAPMT_ONLY;
		if (channel_map.size() > 1)
			list = CCam::CAPMT_ADD;

#ifdef BOXMODEL_CST_HD2
		int ci_use_count = 0;
		for (it = channel_map.begin(); it != channel_map.end(); ++it)
		{
			cam = it->second;
			channel = CServiceManager::getInstance()->FindChannel(it->first);

			if (tunerno >= 0 && tunerno == cDemux::GetSource(cam->getSource())) {
				cCA::GetInstance()->SetTS((CA_DVBCI_TS_INPUT)tunerno);
				ci_use_count++;
				break;
			} else if (filter_channels) {
				if (channel && channel->bUseCI)
					ci_use_count++;
			} else
				ci_use_count++;
		}
		if (ci_use_count == 0) {
			INFO("CI: not used, disabling TS");
			cCA::GetInstance()->SetTS(CA_DVBCI_TS_INPUT_DISABLED);
		}
#endif

		/* what the modules need of a tuner of another box, which sends
		   only the PIDs it is asked for */
		ca_pids::CaIds ci_caids(caids.begin(), caids.end());
		CTunerShare::CaPids ci_ecm;

		for (it = channel_map.begin(); it != channel_map.end(); /*++it*/)
		{
			cam = it->second;
			channel = CServiceManager::getInstance()->FindChannel(it->first);
			++it;
			if(!channel)
				continue;

#if 0
			if (it == channel_map.end())
				list |= CCam::CAPMT_LAST; // FIRST->ONLY or MORE->LAST
#endif

			cam->makeCaPmt(channel, false, list, caids);
			int len;
			unsigned char * buffer = channel->getRawPmt(len);
#if HAVE_CST_HARDWARE
			cam->sendCaPmt(channel->getChannelID(), buffer, len, CA_SLOT_TYPE_SMARTCARD);
#endif
			if (tunerno >= 0 && tunerno != cDemux::GetSource(cam->getSource())) {
				INFO("CI: configured tuner %d do not match %d, skip [%s]", tunerno, cam->getSource(), channel->getName().c_str());
			} else if (filter_channels && !channel->bUseCI) {
				INFO("CI: filter enabled, CI not used for [%s]", channel->getName().c_str());
			} else if(channel->scrambled) {
				useCI = true;
				INFO("CI: use CI for [%s]", channel->getName().c_str());
				ca_pids::Pids ecm = ca_pids::ecmPids(buffer, buffer ? len : 0, ci_caids);
				if (!ecm.empty())
					ci_ecm[channel->getTransponderId()].insert(ecm.begin(), ecm.end());
#if HAVE_CST_HARDWARE
				cam->sendCaPmt(channel->getChannelID(), buffer, len, CA_SLOT_TYPE_CI);
#endif
			}
			//list = CCam::CAPMT_MORE;
#if ! HAVE_CST_HARDWARE
			if((oldmask != newmask) || force_update || (oldmask == newmask && mode && start))
			{
				//temp debug output
				if((oldmask != newmask) || force_update)
					INFO("\033[33m (oldmask != newmask) || force_update)\033[0m");
				else
					INFO("\033[33m (oldmask == newmask && mode && start)\033[0m");

				if(useCI)
				{
					cam->sendCaPmt(channel->getChannelID(), buffer, len, CA_SLOT_TYPE_CI, channel->scrambled, channel->camap, 0, true);
				}
				else
				{
					cam->sendCaPmt(channel->getChannelID(), buffer, len, CA_SLOT_TYPE_CI, false /*channel->scrambled*/, channel->camap, mode, start);
				}
			}
#endif
		}

		CTunerShare::getInstance()->setCaPids(ci_caids, ci_ecm);

	return true;
}

#ifdef HAVE_SOFTCSA
void sendDvbapiSessionStop(CZapitChannel *channel, uint32_t session_id, int capmt_demux, uint8_t capmt_ca_mask)
{
	if (!dvbapi_client || !dvbapi_client->isConnected() || !channel)
		return;

	CCam tmp;
	tmp.setCaMask(capmt_ca_mask);
	/* Explicit floor: a broken allocation (-1) must not rely on
	 * makeCaPmt's implicit 0x00 truncation for the 0x86 byte. */
	if (capmt_demux < 0)
		capmt_demux = 0;
	tmp.setSource(capmt_demux);
	if (!tmp.makeCaPmt(channel, true, CCam::CAPMT_ADD, CaIdVector(), 0x04)) {
		printf("[softcsa] sendDvbapiSessionStop: makeCaPmt failed for session %u (no raw PMT?)\n", session_id);
		return;
	}

	if (!dvbapi_client->sendCaPmt(tmp.getBuffer(), tmp.getLength(), session_id))
		printf("[softcsa] sendDvbapiSessionStop: failed for session %u\n", session_id);
	else
		printf("[softcsa] sendDvbapiSessionStop: NOT_SELECTED sent for session %u (dmx %d)\n",
		       session_id, capmt_demux);
}
#endif

void CCamManager::SetCITuner(int tuner)
{
	tunerno = tuner;
#ifdef BOXMODEL_CST_HD2
	if (tunerno >= 0)
		cCA::GetInstance()->SetTS((CA_DVBCI_TS_INPUT)tunerno);
#endif
}

#ifdef HAVE_SOFTCSA
bool sendCapmtUpdateForSession(CZapitChannel *channel, uint32_t session_id)
{
	if (!channel || session_id == 0)
		return false;
	if (!dvbapi_client || !dvbapi_client->ensureConnected())
		return false;

	CSoftCSAManager *mgr = CSoftCSAManager::getInstance();
	int capmt_demux = mgr->getCapmtDemux(session_id);
	if (capmt_demux < 0)
		capmt_demux = 0;
	uint8_t ca_mask = mgr->getCapmtCaMask(session_id);

	CCam cam;
	cam.setCaMask(ca_mask);
	cam.setSource(capmt_demux);
	/* CAPMT_UPDATE (0x05) per dvbapi v3: same APDU framing as
	 * CAPMT_ONLY/CAPMT_ADD, only the list_management byte differs.
	 * OSCam compares the new ECM-PID list to its current state and
	 * adds/removes ECM filters in-place without dropping CWs. */
	if (!cam.makeCaPmt(channel, true, CCam::CAPMT_UPDATE)) {
		printf("[softcsa] CAPMT_UPDATE makeCaPmt failed for channel %llx session %u (no raw PMT?)\n",
		       (unsigned long long)channel->getChannelID(), session_id);
		return false;
	}

	if (!dvbapi_client->sendCaPmt(cam.getBuffer(), cam.getLength(), session_id)) {
		printf("[softcsa] CAPMT_UPDATE send failed for channel %llx session %u\n",
		       (unsigned long long)channel->getChannelID(), session_id);
		return false;
	}

	printf("[softcsa] CAPMT_UPDATE sent: channel %llx session %u demux=%d ca_mask=0x%02x\n",
	       (unsigned long long)channel->getChannelID(), session_id,
	       capmt_demux, ca_mask);
	return true;
}
#endif
