/*
 * pinrules.h - when the parental lock asks for the PIN
 *
 * Copyright (C) 2026 Thilo Graf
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

/* The rules tuxbox keeps in driver/streamsetup, beside its stream server,
   which ni does not have. They stay in the namespace they have there. */

#ifndef __pinrules_h__
#define __pinrules_h__

namespace streamsetup
{

/* Whether the GUI asks for the PIN before it shows a channel, by the rule the
   channel list zaps by: never with the prompt off, else where the channel's
   lock differs from the default. */
bool pinNeeded(bool prompt_never, bool channel_locked, bool default_locked);

/* Whether the age rating of the programme on air asks for the PIN, where the
   settings go by the signal: from the set age up, and not once the PIN was
   given for that programme. A rating of 0 is none. */
bool ratingNeedsPin(int rating, int lockage, bool unlocked);

/* What decides whether a lock status asks for the PIN, for the live picture
   and for PiP. */
struct LockFacts
{
	int status;              // the age rating of the programme on air, or 0x100
	int lockage;             // the age from which a programme asks
	bool channels_only;      // the setting that ignores ratings
	bool channel_locked;     // the lock of the channel differs from the default
	/* Its picture is not on the screen. A zap to a locked channel always
	   holds it back, also within the time below. */
	bool held_back;
	bool programme_unlocked; // the PIN was given for the programme on air
	bool in_zaptime;         // and for the channel, within the time set for it

	LockFacts() : status(0), lockage(0), channels_only(false), channel_locked(false), held_back(false),
			programme_unlocked(false), in_zaptime(false) {}
};

/* Whether it does. A PIN given for a programme counts until that ends, one
   given for a locked channel for the time set. */
bool asksForPin(const LockFacts &f);

/* The lock status that goes with the programme on air: its age rating, or
   0x100 to ask for the PIN whatever that is. A picture is held back for the
   lock of its channel or for the rating of a programme. A programme without
   a rating keeps it back, except when it follows another one on a channel
   that is not locked. channels_only is the setting that ignores ratings. */
int lockStatus(bool held_back, int rating, bool channel_locked, bool next_programme, bool channels_only);

} // namespace streamsetup

#endif
