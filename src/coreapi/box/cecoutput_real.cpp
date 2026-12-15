/*
 * cecoutput_real.cpp - the CEC group seam bound to the program video decoder
 *
 * Copyright (C) 2026 NI-Team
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
 */

#include <config.h>

#include "coreapi/box/apply_cec.h"

#include <driver/cecvolume.h>
#include <system/settings.h>
#include <zapit/zapit.h>

#include <video_hal.h>

extern cVideo *videoDecoder;
extern SNeutrinoSettings g_settings;

namespace coreapi
{

namespace
{

class RealCecLink : public CecLink
{
	public:
		RealCecLink() : first_mode(true) {}

		/* Volume and mute follow the link the mode leaves. The first mode
		   sent is the start's, or the one of leaving the standby of a timer
		   wakeup: there, with volume and mute over the link libstb-hal
		   opened, the device sets the loudness and the box's own volume
		   goes to 100, which zapit still scales by the volume percentage of
		   the audio stream; otherwise the box keeps the volume it saved or
		   the configured start volume. */
		Status setMode(int mode)
		{
			if (!videoDecoder)
				return Status::Internal;
			cecVolumeFollowLink(videoDecoder->SetCECMode((VIDEO_HDMI_CEC_MODE) mode));
			if (first_mode)
			{
				first_mode = false;
				if (cecVolumeToCec())
				{
					g_settings.current_volume = 100;
					CZapit::getInstance()->SetVolume(100);
				}
			}
			return Status::Ok;
		}

		Status setAutoStandby(int on)
		{
			if (!videoDecoder)
				return Status::Internal;
			videoDecoder->SetCECAutoStandby(on ? true : false);
			return Status::Ok;
		}

		Status setAutoView(int on)
		{
			if (!videoDecoder)
				return Status::Internal;
			videoDecoder->SetCECAutoView(on ? true : false);
			return Status::Ok;
		}

		bool takesAudioDestination() const
		{
#if HAVE_ARM_HARDWARE || HAVE_MIPS_HARDWARE
			return true;
#else
			return false;
#endif
		}

		Status setAudioDestination(int destination)
		{
#if HAVE_ARM_HARDWARE || HAVE_MIPS_HARDWARE
			if (!videoDecoder)
				return Status::Internal;
			videoDecoder->SetAudioDestination(destination);
			// over the link the mode left
			cecVolumeFollowRoute();
			return Status::Ok;
#else
			(void) destination;
			return Status::NotSupported;
#endif
		}

	private:
		bool first_mode;
};

RealCecLink g_real_cec_link;

} // namespace

void installRealCecLink()
{
	setCecLink(&g_real_cec_link);
}

} // namespace coreapi
