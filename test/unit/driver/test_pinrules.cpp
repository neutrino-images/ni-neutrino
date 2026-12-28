/*
 * test_pinrules.cpp - when the parental lock asks for the PIN
 *
 * Copyright (C) 2026 Thilo Graf
 *
 * License: GPL-2.0-or-later
 *
 * The cases tuxbox keeps in test_streamsetup.cpp for these rules.
 */

#include "support/catch.hpp"

#include <driver/pinrules.h>

using namespace streamsetup;

TEST_CASE("the PIN is asked for by the channel list's rule", "[driver][streamsetup][switch]")
{
	// The prompt off: never.
	REQUIRE_FALSE(pinNeeded(true, true, false));
	REQUIRE_FALSE(pinNeeded(true, false, true));
	// On: where the channel's lock differs from the default.
	REQUIRE(pinNeeded(false, true, false));
	REQUIRE(pinNeeded(false, false, true));
	REQUIRE_FALSE(pinNeeded(false, true, true));
	REQUIRE_FALSE(pinNeeded(false, false, false));
}

TEST_CASE("the rating of a programme asks for the PIN from the set age up", "[driver][streamsetup][pip]")
{
	REQUIRE(ratingNeedsPin(16, 16, false));
	REQUIRE(ratingNeedsPin(18, 16, false));
	REQUIRE_FALSE(ratingNeedsPin(12, 16, false));
	// No rating on air, or none known yet.
	REQUIRE_FALSE(ratingNeedsPin(0, 16, false));
	REQUIRE_FALSE(ratingNeedsPin(0, 0, false));
	// The PIN was given for this programme.
	REQUIRE_FALSE(ratingNeedsPin(18, 16, true));
}

TEST_CASE("the PIN counts for a programme until it ends and for a locked channel for the time set", "[driver][streamsetup][pip]")
{
	LockFacts f;
	f.lockage = 16;

	// A rating on a channel without a lock.
	f.status = 12;
	REQUIRE_FALSE(asksForPin(f));
	f.status = 18;
	REQUIRE(asksForPin(f));
	f.programme_unlocked = true;
	REQUIRE_FALSE(asksForPin(f));
	f.held_back = true;
	REQUIRE_FALSE(asksForPin(f));

	// A locked channel without a rating.
	f.programme_unlocked = false;
	f.channel_locked = true;
	f.status = 0x100;
	REQUIRE(asksForPin(f));
	f.in_zaptime = true;
	REQUIRE_FALSE(asksForPin(f));

	// With a rating as well: its programme needs a PIN of its own ...
	f.status = 18;
	REQUIRE(asksForPin(f));
	f.programme_unlocked = true;
	REQUIRE_FALSE(asksForPin(f));
	// ... which does not open the channel once its time is over,
	f.in_zaptime = false;
	REQUIRE(asksForPin(f));
	f.status = 0x100;
	REQUIRE(asksForPin(f));
	// also after a change to the setting that ignores ratings.
	f.channels_only = true;
	REQUIRE(asksForPin(f));
	f.channels_only = false;

	// The picture is on the screen: the programme read once more asks for nothing.
	f.held_back = false;
	REQUIRE_FALSE(asksForPin(f));
	f.status = 18;
	REQUIRE_FALSE(asksForPin(f));

	// Ratings are ignored.
	f.programme_unlocked = false;
	f.channels_only = true;
	REQUIRE_FALSE(asksForPin(f));

	/* The time set is for a locked channel. One without a lock can have it too,
	   from a bouquet that was locked once: it opens no programme held back. */
	LockFacts held;
	held.lockage = 16;
	held.held_back = true;
	held.in_zaptime = true;
	held.status = 0x100;
	REQUIRE(asksForPin(held));
	held.status = 18;
	REQUIRE(asksForPin(held));
	held.status = 0x100;
	held.programme_unlocked = true;
	REQUIRE_FALSE(asksForPin(held));
}
