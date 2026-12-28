/*
 * pinrules.cpp - when the parental lock asks for the PIN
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

#include "pinrules.h"

namespace streamsetup
{

bool pinNeeded(bool prompt_never, bool channel_locked, bool default_locked)
{
	return !prompt_never && channel_locked != default_locked;
}

bool ratingNeedsPin(int rating, int lockage, bool unlocked)
{
	return rating > 0 && rating >= lockage && !unlocked;
}

bool asksForPin(const LockFacts &f)
{
	if (f.status < f.lockage || (f.channels_only && f.status < 0x100))
		return false;
	if (f.programme_unlocked && !(f.channel_locked && f.held_back))
		return false;
	return !(f.channel_locked && f.in_zaptime) || (f.status < 0x100 && !f.programme_unlocked);
}

int lockStatus(bool held_back, int rating, bool channel_locked, bool next_programme, bool channels_only)
{
	const bool stays = channels_only || (rating == 0 && (channel_locked || !next_programme));
	return held_back && stays ? 0x100 : rating;
}

} // namespace streamsetup
