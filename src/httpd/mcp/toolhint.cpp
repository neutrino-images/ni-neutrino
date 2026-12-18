/*
 * toolhint.cpp - what the model can do about a refusal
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

#include "httpd/mcp/toolhint.h"

#include <cstring>

namespace httpd
{
namespace mcp
{

namespace
{

struct Hint
{
	coreapi::ErrorCode code;
	const char        *text;
};

const Hint kHints[] = {
	{ coreapi::ErrorCode::RecordingHoldsTuner,
	  "A recording holds the tuner: stop it with stop_recording, or pick a channel it does not need." },
	{ coreapi::ErrorCode::ChannelNotListed,
	  "The box takes no switch to this channel: a scan no longer finds it, or only a bouquet file names it. Pick another one." },
	{ coreapi::ErrorCode::TimerInThePast, "Pick a programme or a time that has not passed." },
	{ coreapi::ErrorCode::TimerExists, "list_timers shows the timer that is already there." },
	{ coreapi::ErrorCode::AmbiguousChannel, "Retry with one of the names or ids the refusal lists." },
	{ coreapi::ErrorCode::NoSuchChannel,
	  "Look the channel up with list_channels, or use its name as the box lists it." },
	{ coreapi::ErrorCode::NoSuchBouquet, "list_bouquets names the bouquets there are." },
	{ coreapi::ErrorCode::NoSuchEvent,
	  "Look the programme up again with find_programme or channel_schedule; the guide changes." },
	{ coreapi::ErrorCode::NoSuchTimer, "list_timers shows the timers there are." },
	{ coreapi::ErrorCode::NoRunningChannel,
	  "No channel plays live: the box is in standby or plays a recording or a file, "
	  "now_playing says which. A caller with write access can start a channel with "
	  "switch_channel and wake true." },
	{ coreapi::ErrorCode::QueryTooShort, "Search with at least two characters." },
	{ coreapi::ErrorCode::RecordingRunning, "A running recording keeps its start; only its end can move." },
	{ coreapi::ErrorCode::MediumReadOnly,
	  "Tell the user the box may not remove files where this recording lies, such as a read-only share. "
	  "Do not retry." },
	{ coreapi::ErrorCode::BouquetsEditedAtBox,
	  "Tell the user the box is editing or reloading its bouquets right now, so nothing was changed. If "
	  "someone edits them at the box, they finish there first: leave the bouquet editor, or close the "
	  "channel list they changed. A reload ends by itself. Then ask again. Do not retry on your own." },
	{ coreapi::ErrorCode::EmptyWindow, "Make to later than from." },
	{ coreapi::ErrorCode::NotPermitted,
	  "This needs a scope the connection was not granted; ask the user to reconnect with it." },
	{ coreapi::ErrorCode::PluginNotAllowed,
	  "Tell the user the owner has to allow this in the Freigaben screen of the KI tab in ni-web; "
	  "do not try another way." },
	{ coreapi::ErrorCode::SettingsSectionNotAllowed,
	  "Tell the user the owner has to allow this in the Freigaben screen of the KI tab in ni-web; "
	  "do not try another way." },
	{ coreapi::ErrorCode::SettingLocked,
	  "The box's parental lock fixes this setting (settings_schema marks it locked); tell the user "
	  "this setting cannot be changed from here. Do not try another way." },
	{ coreapi::ErrorCode::SettingNotOnThisBox,
	  "This box does not have what the setting controls; tell the user it does not apply to this "
	  "box. Do not try another way." },
	{ coreapi::ErrorCode::SettingConditionNotMet,
	  "Read the refusal's detail first: it names the settings that do not allow this one right now. "
	  "Such a setting may belong to another section. Change it first, after telling the user: in a write "
	  "of its own section if the owner allowed that section, else tell the user to change it on the box; "
	  "then write this one again. A setting of the same section may go into the same call. "
	  "If you already sent it and it was refused, fix that refusal first. If the setting is one half of a "
	  "pair (settings_schema marks it pair): send a start channel by its id alone, the box fills the name; "
	  "send the city and location of the weather together. If two values contradict each other or one "
	  "plugin is in two lists, correct the values; sending the same call again will be refused again." },
	{ coreapi::ErrorCode::SettingNotWritten,
	  "If the error lists settings as written, those did land: do not send them again. Fix each "
	  "one that was not written by its own code and send only those: setting-condition-not-met needs "
	  "the settings it depends on changed first, a value refused for itself needs another value, "
	  "setting-locked and setting-not-on-this-box cannot be changed from here. One refused with "
	  "setting-not-written itself could not be stored by the box; try it once more later." },
	{ coreapi::ErrorCode::SettingsSectionDenied,
	  "No AI client may ever change this section or credential; tell the user to change it in "
	  "ni-web directly. Do not try another way." },
	{ coreapi::ErrorCode::PluginRunning,
	  "A plugin the box started has not ended yet, and the box starts no second one; list_plugins says when it is "
	  "free again. Tell the user, and do not start it again at once." },
};

bool takes(const Endpoint &ep, const char *name)
{
	for (size_t i = 0; i < ep.param_count && ep.params != NULL; ++i)
		if (ep.params[i].name != NULL && std::strcmp(ep.params[i].name, name) == 0)
			return true;
	return false;
}

bool declares(const Endpoint &ep, coreapi::ErrorCode code)
{
	for (size_t i = 0; i < ep.refusal_count && ep.refusals != NULL; ++i)
		if (ep.refusals[i].code == code)
			return true;
	return false;
}

const char kArchivePrefix[] = "/api/v1/recordings/archive";

bool isArchiveRoute(const Endpoint &ep)
{
	return ep.path != NULL && std::strncmp(ep.path, kArchivePrefix, sizeof(kArchivePrefix) - 1) == 0;
}

// The routes that switch the box to a channel or a mode, which a plugin on the screen holds up.
bool isSwitchingRoute(const Endpoint &ep)
{
	if (ep.path == NULL)
		return false;
	if (ep.method == Put)
		return std::strcmp(ep.path, "/mcp/tools/switch_channel") == 0;
	return ep.method == Post && (std::strcmp(ep.path, "/api/v1/zap") == 0 || std::strcmp(ep.path, "/api/v1/mode") == 0);
}

bool isPluginStartRoute(const Endpoint &ep)
{
	return ep.method == Post && ep.path != NULL && std::strcmp(ep.path, "/api/v1/plugins/{name}/start") == 0;
}

} // namespace

const char *retryHint(coreapi::ErrorCode code, const Endpoint &ep)
{
	if (code == coreapi::ErrorCode::BoxInStandby)
		return takes(ep, "wake") ? "Retry with wake true."
		                         : "Wake the box with switch_channel and wake true, "
		                           "or with set_standby (on false), which needs the system scope.";
	if (code == coreapi::ErrorCode::PlaybackRunning)
		return takes(ep, "stop_playback") ? "Retry with stop_playback true." : NULL;
	/* A switch of channel or mode waits for the plugin, starting a plugin keeps the words for a
	   second start from the table above, and every other command a running plugin holds up is
	   refused for the same reason. A plugin a timer started may run with nothing on the screen. */
	if (code == coreapi::ErrorCode::PluginRunning && isSwitchingRoute(ep))
		return "A plugin the box started is still running, and the box switches neither channel nor mode until it "
		       "ends. If it is on the screen, the user can close it at the box; list_plugins says when it has "
		       "ended. Then ask again.";
	if (code == coreapi::ErrorCode::PluginRunning && !isPluginStartRoute(ep))
		return "A plugin the box started is still running, and the box does not do this while it runs. If it is "
		       "on the screen, the user can close it at the box; list_plugins says when it has ended. Then ask "
		       "again.";
	// The archive and a running recording are looked up through different tools.
	if (code == coreapi::ErrorCode::NoSuchRecording)
		return isArchiveRoute(ep) ? "list_archive shows the finished recordings and their ids."
		                         : "list_recordings shows what is recording.";
	// A route's own not-permitted is about what was asked, and its words say what to do.
	if (code == coreapi::ErrorCode::NotPermitted && declares(ep, code))
		return NULL;
	for (size_t i = 0; i < sizeof(kHints) / sizeof(kHints[0]); ++i)
		if (kHints[i].code == code)
			return kHints[i].text;
	return NULL;
}

} // namespace mcp
} // namespace httpd
