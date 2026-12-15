/*
 * test_settingstable.cpp - tests for the settings table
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

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "support/catch.hpp"

#include "coreapi/base/schema.h"
#include "coreapi/settings/settings.h"
#include "coreapi/settings/settingsfield.h"
#include "coreapi/settings/settingstable.h"
#include "support/fakes.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

/* The table held to its own rules, which is the part no reading of the program's source
   can answer. Whether a row says what the program says is checked beside this; whether
   the rows make a table is checked here.

   A key declared twice and a row that is not sane are already cases of their own. What
   is left is the one thing a row says about another row: a condition naming a key, which
   is a pointer to a row written as text and checked by nothing at all. Declared against
   a key that was renamed, the condition holds every time, so the setting is shown where
   it does not apply and no run ever says so. */

#include "support/counts.h"

using namespace coreapi;

namespace
{


// A row of every kind the check has to hold, so that what it walks does not
// depend on which kinds the shipped table happens to carry.
const Condition kOnRow[] =
{
	{ "fixture_flag", CompareOp::Ne, 0, NULL, 0, NULL, NULL, 0 }
};

const Condition kOnNothing[] =
{
	{ "fixture_no_such_key", CompareOp::Ne, 0, NULL, 0, NULL, NULL, 0 }
};

const Descriptor kSound[] =
{
	{
		"fixture_flag", ValueType::Bool, "fixture", "fixture.flag", NULL,
		0, 1, NULL, 0, 0, NULL, false, false, COREAPI_ALWAYS, COREAPI_NO_FIELD,
		NULL, NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL
	},
	{
		"fixture_gated", ValueType::Int, "fixture", "fixture.gated", NULL,
		0, 9, NULL, 0, 0, NULL, false, false, COREAPI_CONDITIONS(kOnRow), COREAPI_NO_FIELD,
		NULL, NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL
	}
};

const Descriptor kDangling[] =
{
	{
		"fixture_flag", ValueType::Bool, "fixture", "fixture.flag", NULL,
		0, 1, NULL, 0, 0, NULL, false, false, COREAPI_ALWAYS, COREAPI_NO_FIELD,
		NULL, NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL
	},
	{
		"fixture_gated", ValueType::Int, "fixture", "fixture.gated", NULL,
		0, 9, NULL, 0, 0, NULL, false, false, COREAPI_CONDITIONS(kOnNothing), COREAPI_NO_FIELD,
		NULL, NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL
	}
};

// The same mistakes inside a group, which is where a comparison names its key
// once its row offers alternatives, and a text test held against a number.
const Condition kAlternatives[] =
{
	{ "fixture_flag", CompareOp::Ne, 0, NULL, 0, NULL, NULL, 0 },
	{ "fixture_no_such_key", CompareOp::Ne, 0, NULL, 0, NULL, NULL, 0 }
};

const Condition kInGroup[] =
{
	{ NULL, CompareOp::Eq, 0, NULL, 0, NULL, COREAPI_ANY(kAlternatives) }
};

const Condition kTextOfNumber[] =
{
	{ "fixture_flag", CompareOp::TextValid, 0, NULL, 0, "XXXX", NULL, 0 }
};

const Condition kNumberOfText[] =
{
	{ "fixture_text", CompareOp::Ne, 0, NULL, 0, NULL, NULL, 0 }
};

const Descriptor kDanglingInGroup[] =
{
	{
		"fixture_flag", ValueType::Bool, "fixture", "fixture.flag", NULL,
		0, 1, NULL, 0, 0, NULL, false, false, COREAPI_ALWAYS, COREAPI_NO_FIELD,
		NULL, NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL
	},
	{
		"fixture_gated", ValueType::Int, "fixture", "fixture.gated", NULL,
		0, 9, NULL, 0, 0, NULL, false, false, COREAPI_CONDITIONS(kInGroup), COREAPI_NO_FIELD,
		NULL, NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL
	}
};

const Descriptor kWrongKind[] =
{
	{
		"fixture_flag", ValueType::Bool, "fixture", "fixture.flag", NULL,
		0, 1, NULL, 0, 0, NULL, false, false, COREAPI_ALWAYS, COREAPI_NO_FIELD,
		NULL, NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL
	},
	{
		"fixture_text", ValueType::String, "fixture", "fixture.text", NULL,
		0, 0, NULL, 0, 0, "", false, false, COREAPI_ALWAYS, COREAPI_NO_FIELD,
		NULL, NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL
	},
	{
		"fixture_gated", ValueType::Int, "fixture", "fixture.gated", NULL,
		0, 9, NULL, 0, 0, NULL, false, false, COREAPI_CONDITIONS(kTextOfNumber), COREAPI_NO_FIELD,
		NULL, NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL
	},
	{
		"fixture_other", ValueType::Int, "fixture", "fixture.other", NULL,
		0, 9, NULL, 0, 0, NULL, false, false, COREAPI_CONDITIONS(kNumberOfText), COREAPI_NO_FIELD,
		NULL, NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL
	}
};

// Every comparison a row carries, those inside a group included, because a
// group names no key of its own.
std::vector<const Condition *> comparisonsOf(const Descriptor &d)
{
	std::vector<const Condition *> out;
	for (size_t c = 0; d.conditions != NULL && c < d.condition_count; ++c)
	{
		const Condition &one = d.conditions[c];
		if (!conditionIsGroup(one))
		{
			out.push_back(&one);
			continue;
		}
		for (size_t m = 0; one.any_of != NULL && m < one.any_count; ++m)
			out.push_back(&one.any_of[m]);
	}
	return out;
}

/* Why a comparison cannot be answered, empty where it can: its key names no row,
   or a text test names a number or a number test names text. Either way the
   reader is handed nothing and the setting is shown every time. */
std::string conditionFault(const Condition &c)
{
	if (c.key == NULL)
		return "names no declared key";
	const Result<Descriptor> target = settings::describe(c.key);
	if (!target.ok())
		return "names no declared key";
	const bool text = target.value().type == ValueType::String;
	if ((c.op == CompareOp::TextValid) != text)
		return text ? "compares text as a number" : "tests a number as text";
	return "";
}

// Every condition of the installed table that names a key the table declares,
// and how many were looked at. Written once and driven over the fixtures as
// well as over the shipped table, so what the case below asserts is what it
// proves it can refuse.
size_t danglingConditions(size_t &looked)
{
	size_t bad = 0;
	looked = 0;
	for (size_t i = 0; i < settingsTableCount(); ++i)
	{
		const std::vector<const Condition *> all = comparisonsOf(settingsTable()[i]);
		for (size_t c = 0; c < all.size(); ++c)
		{
			++looked;
			if (!conditionFault(*all[c]).empty())
				++bad;
		}
	}
	return bad;
}

// A choice offered only while another row holds, which is a pointer to a row
// written as text exactly as a row's own conditions are.
#define WHEN_ENUM(name, cond) \
	const EnumValue name[] = \
	{ \
		{ 0, "fixture.always", NULL, NULL, NULL, 0 }, \
		{ 1, "fixture.sometimes", NULL, NULL, COREAPI_CONDITIONS(cond) } \
	}
WHEN_ENUM(kWhenSound, kOnRow);
WHEN_ENUM(kWhenDangling, kOnNothing);
WHEN_ENUM(kWhenWrongKind, kTextOfNumber);

#define WHEN_TABLE(name, list) \
	const Descriptor name[] = \
	{ \
		{ \
			"fixture_flag", ValueType::Bool, "fixture", "fixture.flag", NULL, \
			0, 1, NULL, 0, 0, NULL, false, false, COREAPI_ALWAYS, COREAPI_NO_FIELD, \
			NULL, NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL \
		}, \
		{ \
			"fixture_choice", ValueType::Enum, "fixture", "fixture.choice", NULL, \
			0, 0, COREAPI_VALUES(list), 0, NULL, false, false, COREAPI_ALWAYS, COREAPI_NO_FIELD, \
			NULL, NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL \
		} \
	}
WHEN_TABLE(kWhenSoundTable, kWhenSound);
WHEN_TABLE(kWhenDanglingTable, kWhenDangling);
WHEN_TABLE(kWhenWrongKindTable, kWhenWrongKind);

// The comparisons of every `when` the installed table carries that cannot be
// answered, and how many were looked at.
size_t danglingWhens(size_t &looked)
{
	size_t bad = 0;
	looked = 0;
	for (size_t i = 0; i < settingsTableCount(); ++i)
	{
		const Descriptor &d = settingsTable()[i];
		for (size_t v = 0; d.values != NULL && v < d.value_count; ++v)
		{
			const EnumValue &e = d.values[v];
			for (size_t c = 0; e.when != NULL && c < e.when_count; ++c)
			{
				if (!conditionIsGroup(e.when[c]))
				{
					++looked;
					if (!conditionFault(e.when[c]).empty())
						++bad;
					continue;
				}
				for (size_t m = 0; e.when[c].any_of != NULL && m < e.when[c].any_count; ++m)
				{
					++looked;
					if (!conditionFault(e.when[c].any_of[m]).empty())
						++bad;
				}
			}
		}
	}
	return bad;
}

} // namespace

/* The check proves itself over a table written to fail it before it is asked
   about the program's, because a table that declared no condition at all would
   otherwise pass this by looking at nothing, and that is exactly the shape a
   check has when it has stopped working. */
TEST_CASE("a condition naming a key nothing declares is caught", "[settingstable]")
{
	size_t looked = 0;

	{
		InstalledSettingsTable sound(kSound, sizeof(kSound) / sizeof(kSound[0]));
		REQUIRE(danglingConditions(looked) == 0);
		REQUIRE(looked == 1);
	}

	{
		InstalledSettingsTable dangling(kDangling, sizeof(kDangling) / sizeof(kDangling[0]));
		REQUIRE(danglingConditions(looked) == 1);
		REQUIRE(looked == 1);
	}

	{
		InstalledSettingsTable grouped(kDanglingInGroup, sizeof(kDanglingInGroup) / sizeof(kDanglingInGroup[0]));
		REQUIRE(danglingConditions(looked) == 1);
		REQUIRE(looked == 2);
	}

	{
		InstalledSettingsTable wrong(kWrongKind, sizeof(kWrongKind) / sizeof(kWrongKind[0]));
		REQUIRE(danglingConditions(looked) == 2);
		REQUIRE(looked == 2);
	}
}

TEST_CASE("every condition the program declares names a key it declares", "[settingstable]")
{
	// A row may ask the box whether it has what the row controls.
	FakeSystemSource row_box;
	InstalledSystemSource installed_row_box(&row_box);
	REQUIRE(settingsTableCount() > 0);

	size_t looked = 0;
	for (size_t i = 0; i < settingsTableCount(); ++i)
	{
		const Descriptor &d = settingsTable()[i];
		const std::vector<const Condition *> all = comparisonsOf(d);
		for (size_t c = 0; c < all.size(); ++c)
		{
			++looked;
			INFO("row " << d.key << " is shown when " << (all[c]->key ? all[c]->key : "(none)") << " holds");
			CHECK(conditionFault(*all[c]) == "");
		}
	}

	/* The count and not merely the comparison: a condition is carried by the
	   row it gates, so a section that stopped being linked takes its conditions
	   with it and this case goes on passing over the ones that remain. The case
	   above is what says a bad condition would be refused. */
	INFO("conditions checked: " << looked);
	recordCount("conditions checked", looked);
}

/* A key misspelt in the list holds no row, so the row it meant stays writable on a
   locked box and nothing else would say so. */
TEST_CASE("every key the parental lock holds is a declared parental row", "[settingstable]")
{
	size_t count = 0;
	const char *const *keys = parentalLockKeys(count);
	REQUIRE(count == 4);
	for (size_t i = 0; i < count; ++i)
	{
		INFO("held key " << keys[i]);
		const Descriptor *d = settings::findRow(keys[i]);
		REQUIRE(d != NULL);
		CHECK(std::string(d->section) == "parental");
		// clearSecret writes a secret row without asking the lock.
		CHECK_FALSE(d->secret);
		CHECK(heldByParentalLock(keys[i]));
	}
	CHECK_FALSE(heldByParentalLock("parentallock_pincode"));
	CHECK_FALSE(heldByParentalLock(NULL));
}

/* A row names its heading as an object, so a heading that does not exist does not compile.
   What still compiles is a heading of the wrong section, which the answer would list on a
   page it is not on, and two headings of one section in one place, which leaves the order
   of the two to chance. */
TEST_CASE("every heading a row stands under is one of its section, in a place of its own", "[settingstable]")
{
	std::vector<const MenuGroup *> seen;
	for (size_t i = 0; i < settingsTableCount(); ++i)
	{
		const Descriptor &d = settingsTable()[i];
		if (d.group == NULL)
			continue;
		INFO("row " << d.key << " of " << d.section << " under " << d.group->label_key);
		REQUIRE(d.group->section != NULL);
		REQUIRE(d.group->label_key != NULL);
		CHECK(std::string(d.group->section) == d.section);
		CHECK(std::string(d.group->label_key) != "");
		CHECK(d.group->order > 0);
		if (std::find(seen.begin(), seen.end(), d.group) == seen.end())
			seen.push_back(d.group);
	}
	REQUIRE_FALSE(seen.empty());
	for (size_t g = 0; g < seen.size(); ++g)
	{
		for (size_t h = 0; h < g; ++h)
		{
			INFO("headings " << seen[h]->label_key << " and " << seen[g]->label_key << " of " << seen[g]->section);
			if (std::string(seen[h]->section) != seen[g]->section)
				continue;
			CHECK(seen[h]->order != seen[g]->order);
			CHECK(std::string(seen[h]->label_key) != seen[g]->label_key);
		}
	}
}

TEST_CASE("the HDMI-CEC rows stand under one heading and the picture's own rows under none", "[settingstable]")
{
	const char *const cec[] = { "hdmi_cec_mode", "hdmi_cec_view_on", "hdmi_cec_standby", "hdmi_cec_wakeup", "hdmi_cec_sleep", "hdmi_cec_volume" };
	for (size_t i = 0; i < sizeof(cec) / sizeof(cec[0]); ++i)
	{
		INFO(cec[i]);
		const Descriptor *d = settings::findRow(cec[i]);
		REQUIRE(d != NULL);
		CHECK(d->group == &kVideoCec);
	}
	CHECK(std::string(kVideoCec.label_key) == "videomenu.hdmi_cec");
	CHECK(std::string(kVideoCec.section) == "video");
	const Descriptor *mode = settings::findRow("video_Mode");
	REQUIRE(mode != NULL);
	CHECK(mode->group == NULL);
}

/* The declared side alone, split by section, which is the unit the remaining
   work is done in. The breakdown is reported and the total is not: it is the
   denominator every other count here is a fraction of, and a fraction of a
   number nothing holds says nothing. */
TEST_CASE("the declared count is what this build links", "[settingstable]")
{
	REQUIRE(settingsTableCount() > 0);
	recordCount("rows this build links", settingsTableCount());

	std::map<std::string, size_t> bySection;
	for (size_t i = 0; i < settingsTableCount(); ++i)
		bySection[settingsTable()[i].section]++;

	std::string breakdown;
	for (std::map<std::string, size_t>::const_iterator it = bySection.begin();
	     it != bySection.end(); ++it)
	{
		char n[32];
		snprintf(n, sizeof(n), "%u", (unsigned) it->second);
		breakdown += (breakdown.empty() ? "" : ", ");
		breakdown += it->first + " " + n;
	}

	INFO("settings declared: " << settingsTableCount()
	     << " in " << bySection.size() << " sections: " << breakdown);
	CHECK(bySection.size() > 0);
}

/* The other half of the coverage, which is what the tables leave out. The
   arithmetic against the settings struct is a check over the source and cannot
   be run from here; what can be is that the list is a list of settings no row
   declares, which is the one way it could be right about the count and wrong
   about the fields. */
TEST_CASE("every setting listed as undeclared is one no row declares", "[settingstable]")
{
	size_t count = 0;
	const UndeclaredSetting *listed = settingsUndeclared(count);

	REQUIRE(listed != NULL);
	REQUIRE(count > 0);

	std::map<std::string, size_t> declared;
	for (size_t i = 0; i < settingsTableCount(); ++i)
		if (settingsTable()[i].field.name != NULL)
			declared[settingsTable()[i].field.name]++;

	std::map<std::string, size_t> seen;
	for (size_t i = 0; i < count; ++i)
	{
		const UndeclaredSetting &u = listed[i];

		INFO("entry " << i);
		REQUIRE(u.where.name != NULL);
		INFO("field " << u.where.name);

		// A reason is the whole point of listing it rather than leaving it out.
		REQUIRE(u.reason != NULL);
		CHECK(u.reason[0] != '\0');

		/* The same field written by the same macro a row writes, so what is
		   listed is a setting and not a name. A list or an array of structs is
		   named for the list alone and reads and writes nothing, which is the one
		   case where neither a number nor a text is there. */
		const bool number = (u.where.read_number != NULL);
		const bool text = (u.where.read_text != NULL);
		const bool aggregate = !number && !text && u.where.ask == NULL && u.where.extra == NULL &&
		                       u.where.origin == FieldOrigin::Nowhere;
		CHECK((number != text) != aggregate);

		CHECK(declared.count(u.where.name) == 0);
		seen[u.where.name]++;
		CHECK(seen[u.where.name] == 1);
	}

	INFO("listed as undeclared: " << count);
	CHECK(count > 0);
}

/* The rows the build links against the rows the source declares. Every case here and
   beside it walks settingsTable(), so a section left out of the join takes its rows out
   of every one of them at once and each still ends in a count above nought. Removing one
   insert from the join dropped a fifth of the suite's assertions and nothing said so.

   The accessors are named here rather than counted, because a count is what a dropped
   section still satisfies. That this list is the same list the header declares is
   checked as text beside the suite. */
namespace
{

struct SectionTable
{
	const char             *name;
	const Descriptor *(*rows)(size_t &count);
};

const SectionTable kSectionTables[] =
{
	{ "audio",     &settingsTableAudio },
	{ "osd",       &settingsTableOsd },
	{ "misc",      &settingsTableMisc },
	{ "video",     &settingsTableVideo },
	{ "recording", &settingsTableRecording },
	{ "channel",   &settingsTableChannel },
	{ "network",   &settingsTableNetwork },
	{ "weather",   &settingsTableWeather },
	{ "keys",      &settingsTableKeys },
	{ "display",   &settingsTableDisplay },
	{ "player",    &settingsTablePlayer },
	{ "parental",  &settingsTableParental },
	{ "cam",       &settingsTableCam },
	{ "hdd",       &settingsTableHdd },
	{ "update",    &settingsTableUpdate },
	{ "theme",     &settingsTableTheme },
	{ "elements",  &settingsTableElements },
	{ "lists",     &settingsTableLists }
};

std::string text(const char *s)
{
	return (s != NULL) ? std::string(s) : std::string("(none)");
}

} // namespace

TEST_CASE("every row a section table answers with is one the joined table carries", "[settingstable]")
{
	REQUIRE(settingsTableCount() > 0);

	std::map<std::string, const Descriptor *> linked;
	for (size_t i = 0; i < settingsTableCount(); ++i)
		linked[settingsTable()[i].key] = &settingsTable()[i];

	size_t total = 0;
	for (size_t s = 0; s < sizeof(kSectionTables) / sizeof(kSectionTables[0]); ++s)
	{
		size_t count = 0;
		const Descriptor *rows = kSectionTables[s].rows(count);

		INFO("section table " << kSectionTables[s].name);
		REQUIRE(rows != NULL);
		REQUIRE(count > 0);
		total += count;

		for (size_t i = 0; i < count; ++i)
		{
			INFO("row " << rows[i].key << " of the " << kSectionTables[s].name << " table");
			std::map<std::string, const Descriptor *>::const_iterator it = linked.find(rows[i].key);
			CHECK(it != linked.end());
			if (it == linked.end())
				continue;

			// The row and not merely the key, so a join that put one section's
			// rows in twice under another's name is refused as well.
			CHECK(it->second->type == rows[i].type);
			CHECK(text(it->second->section) == text(rows[i].section));
			CHECK(text(it->second->label_key) == text(rows[i].label_key));
			CHECK(text(it->second->field.name) == text(rows[i].field.name));
		}
	}

	INFO("rows the section tables answer with: " << total
	     << ", rows the joined table carries: " << settingsTableCount());
	REQUIRE(settingsTableCount() >= total);
}

/* A choice that depends on a row that was renamed is offered every time, which no
   run would say. Held to the same rule as a row's own conditions, and proved over
   tables written to fail it, because the shipped table carries none yet. */
TEST_CASE("a choice's condition naming a key nothing declares is caught", "[settingstable]")
{
	size_t looked = 0;

	{
		InstalledSettingsTable sound(kWhenSoundTable, sizeof(kWhenSoundTable) / sizeof(kWhenSoundTable[0]));
		REQUIRE(danglingWhens(looked) == 0);
		REQUIRE(looked == 1);
	}
	{
		InstalledSettingsTable dangling(kWhenDanglingTable, sizeof(kWhenDanglingTable) / sizeof(kWhenDanglingTable[0]));
		REQUIRE(danglingWhens(looked) == 1);
		REQUIRE(looked == 1);
	}
	{
		InstalledSettingsTable wrong(kWhenWrongKindTable, sizeof(kWhenWrongKindTable) / sizeof(kWhenWrongKindTable[0]));
		REQUIRE(danglingWhens(looked) == 1);
		REQUIRE(looked == 1);
	}
}

TEST_CASE("every choice condition the program declares names a key it declares", "[settingstable]")
{
	FakeSystemSource row_box;
	InstalledSystemSource installed_row_box(&row_box);
	REQUIRE(settingsTableCount() > 0);

	size_t looked = 0;
	CHECK(danglingWhens(looked) == 0);
}

/* sanity reads the constant, because a table is checked with no box to ask, so
   what a box function answers is held to the same bounds here, once for each
   kind of display the functions ask about. */
TEST_CASE("every default function answers inside its row's own bounds", "[settingstable]")
{
	FakeSystemSource box;
	InstalledSystemSource installed(&box);
	const display_type_t kinds[] = { HW_DISPLAY_NONE, HW_DISPLAY_LED_ONLY, HW_DISPLAY_LED_NUM,
					 HW_DISPLAY_LINE_TEXT, HW_DISPLAY_GFX };

	size_t checked = 0;
	for (size_t k = 0; k < sizeof(kinds) / sizeof(kinds[0]); ++k)
	{
		box.caps.display_type = kinds[k];
		for (size_t i = 0; i < settingsTableCount(); ++i)
		{
			const Descriptor &d = settingsTable()[i];
			if (d.default_fn == NULL)
				continue;
			Descriptor as_constant = d;
			as_constant.default_int = d.default_fn();
			INFO("row " << d.key << " answers " << as_constant.default_int);
			CHECK(descriptorIsSane(as_constant));
			++checked;
		}
	}
	INFO("answers checked: " << checked);
	CHECK(checked > 0);
}

/* The builders are what every table is written with, and the tables use only some
   of what they offer. Each case writes the same row twice, once through the
   builders and once by position, and holds the two to each other member by member:
   a builder that put a value in the wrong member would read as right on the page
   and be wrong in every row that used it. The builders are constexpr, so the
   arrays here being constants is part of what is held. */
namespace
{
bool builderBoxHas() { return true; }
bool builderEntryOffered() { return true; }
long builderDefault() { return 3; }
long builderLow(const ValueLookup *) { return 1; }
long builderHigh(const ValueLookup *) { return 9; }
bool builderChoices(std::vector<SettingChoice> &) { return true; }
bool builderLabel(const Descriptor &, std::string &) { return true; }

constexpr long kBuilderModes[] = { 1, 2 };
constexpr Condition kBuilderInner[] =
{
	when("inner_a").is(1),
	when("inner_b").atLeast(2)
};
constexpr Condition kBuilderConditions[] =
{
	when("c_eq").is(1),
	when("c_ne").isNot(2),
	when("c_lt").below(3),
	when("c_le").atMost(4),
	when("c_gt").above(5),
	when("c_ge").atLeast(6),
	when("c_in").oneOf(kBuilderModes),
	when("c_text").textValid("placeholder"),
	anyOf(kBuilderInner)
};
const Condition kBuilderByPosition[] =
{
	{ "c_eq", CompareOp::Eq, 1, NULL, 0, NULL, NULL, 0 },
	{ "c_ne", CompareOp::Ne, 2, NULL, 0, NULL, NULL, 0 },
	{ "c_lt", CompareOp::Lt, 3, NULL, 0, NULL, NULL, 0 },
	{ "c_le", CompareOp::Le, 4, NULL, 0, NULL, NULL, 0 },
	{ "c_gt", CompareOp::Gt, 5, NULL, 0, NULL, NULL, 0 },
	{ "c_ge", CompareOp::Ge, 6, NULL, 0, NULL, NULL, 0 },
	{ "c_in", CompareOp::In, 0, kBuilderModes, 2, NULL, NULL, 0 },
	{ "c_text", CompareOp::TextValid, 0, NULL, 0, "placeholder", NULL, 0 },
	{ NULL, CompareOp::Eq, 0, NULL, 0, NULL, kBuilderInner, 2 }
};

constexpr EnumValue kBuilderEntries[] =
{
	option(0).label("options.off"),
	option(1).text("ext4").availableIf(builderEntryOffered),
	option(2).label("options.on").offeredWhen(kBuilderInner)
};
const EnumValue kBuilderEntriesByPosition[] =
{
	{ 0, "options.off", NULL, NULL, NULL, 0 },
	{ 1, NULL, "ext4", builderEntryOffered, NULL, 0 },
	{ 2, "options.on", NULL, NULL, kBuilderInner, 2 }
};

const MenuGroup kBuilderGroup = { "builder", "builder.group", 1 };

constexpr TextRule kBuilderRule = { TextKind::Pin, 4, 4, "0123456789", MustExist::No, NULL, false };

bool sameField(const FieldRef &a, const FieldRef &b)
{
	return a.read_number == b.read_number && a.write_number == b.write_number &&
	       a.int_pointer == b.int_pointer && a.fits_number == b.fits_number && a.read_text == b.read_text &&
	       a.write_text == b.write_text && a.ask == b.ask && a.tell == b.tell && a.name == b.name &&
	       a.origin == b.origin && a.available == b.available && a.otherwise == b.otherwise;
}

bool sameDescriptor(const Descriptor &a, const Descriptor &b)
{
	return a.key == b.key && a.type == b.type && a.section == b.section && a.label_key == b.label_key &&
	       a.hint_key == b.hint_key && a.min == b.min && a.max == b.max && a.values == b.values &&
	       a.value_count == b.value_count && a.default_int == b.default_int &&
	       a.default_string == b.default_string && a.needs_restart == b.needs_restart && a.secret == b.secret &&
	       a.conditions == b.conditions && a.condition_count == b.condition_count && sameField(a.field, b.field) &&
	       a.unit_key == b.unit_key && a.text == b.text &&
	       a.choices_from == b.choices_from && a.min_now == b.min_now && a.max_now == b.max_now &&
	       a.default_fn == b.default_fn && a.read_outside == b.read_outside && a.label_from == b.label_from &&
	       a.group == b.group &&
	       (a.menu_label_key == NULL ? std::string() : a.menu_label_key) == (b.menu_label_key == NULL ? std::string() : b.menu_label_key);
}

bool sameCondition(const Condition &a, const Condition &b)
{
	return std::string(a.key == NULL ? "" : a.key) == (b.key == NULL ? "" : b.key) && (a.key == NULL) == (b.key == NULL) &&
	       a.op == b.op && a.value == b.value && a.values == b.values && a.value_count == b.value_count &&
	       (a.text == NULL) == (b.text == NULL) && (a.text == NULL || std::string(a.text) == b.text) &&
	       a.any_of == b.any_of && a.any_count == b.any_count;
}

bool sameEntry(const EnumValue &a, const EnumValue &b)
{
	return a.value == b.value && (a.label_key == NULL) == (b.label_key == NULL) &&
	       (a.label_key == NULL || std::string(a.label_key) == b.label_key) &&
	       (a.label_text == NULL) == (b.label_text == NULL) &&
	       (a.label_text == NULL || std::string(a.label_text) == b.label_text) && a.available == b.available &&
	       a.when == b.when && a.when_count == b.when_count;
}

// Whether two rows written to say the same agree in every member that holds text,
// which a pointer comparison cannot say for two literals.
bool sameRowText(const Descriptor &a, const Descriptor &b)
{
	const char *x[] = { a.key, a.section, a.label_key, a.hint_key, a.default_string, a.unit_key };
	const char *y[] = { b.key, b.section, b.label_key, b.hint_key, b.default_string, b.unit_key };
	for (size_t i = 0; i < sizeof(x) / sizeof(x[0]); ++i)
	{
		if ((x[i] == NULL) != (y[i] == NULL) || (x[i] != NULL && std::string(x[i]) != y[i]))
			return false;
	}
	return true;
}

// Pointers to literals differ between two spellings of one text, so the rows are
// held to each other with the text members blanked once they have been compared.
Descriptor withoutText(Descriptor d)
{
	d.key = d.section = d.label_key = d.hint_key = d.default_string = d.unit_key = NULL;
	d.field.name = NULL;
	return d;
}
} // anonymous namespace

TEST_CASE("a condition built by name is the one written by position", "[settingstable][builders]")
{
	const size_t n = sizeof(kBuilderConditions) / sizeof(kBuilderConditions[0]);
	REQUIRE(n == sizeof(kBuilderByPosition) / sizeof(kBuilderByPosition[0]));
	for (size_t i = 0; i < n; ++i)
	{
		INFO("condition " << i);
		CHECK(sameCondition(kBuilderConditions[i], kBuilderByPosition[i]));
	}
	CHECK(conditionIsGroup(kBuilderConditions[n - 1]));
}

TEST_CASE("an entry built by name is the one written by position", "[settingstable][builders]")
{
	const size_t n = sizeof(kBuilderEntries) / sizeof(kBuilderEntries[0]);
	REQUIRE(n == sizeof(kBuilderEntriesByPosition) / sizeof(kBuilderEntriesByPosition[0]));
	for (size_t i = 0; i < n; ++i)
	{
		INFO("entry " << i);
		CHECK(sameEntry(kBuilderEntries[i], kBuilderEntriesByPosition[i]));
	}
}

TEST_CASE("a row built by name is the one written by position", "[settingstable][builders]")
{
	// Every call a row has, so a call that set the wrong member shows here.
	const Descriptor built = intRow("builder_row")
		.section("builder")
		.label("builder.label")
		.menuLabel("builder.menu")
		.group(&kBuilderGroup)
		.labelFrom(builderLabel)
		.hint("builder.hint")
		.range(1, 9)
		.defaultValue(2)
		.defaultFrom(builderDefault)
		.values(kBuilderEntries)
		.unit("builder.unit")
		.text(kBuilderRule)
		.choicesFrom(builderChoices)
		.minNow(builderLow)
		.maxNow(builderHigh)
		.needsRestart()
		.readOutside()
		.secret()
		.changeableWhen(kBuilderConditions)
		.availableIf(builderBoxHas)
		.field(COREAPI_NUMBER_FIELD(auto_lang));

	Descriptor by_position = {
		"builder_row", ValueType::Int, "builder", "builder.label", "builder.hint", 1, 9,
		kBuilderEntries, 3, 2, NULL, true, true, kBuilderConditions, 9,
		COREAPI_NUMBER_FIELD(auto_lang), "builder.unit", &kBuilderRule, builderChoices, builderLow,
		builderHigh, builderDefault, true, "builder.menu", builderLabel, &kBuilderGroup
	};
	by_position.field.available = builderBoxHas;

	CHECK(sameRowText(built, by_position));
	CHECK(sameDescriptor(withoutText(built), withoutText(by_position)));
}

TEST_CASE("the kinds of row start from the bounds and defaults their kind has", "[settingstable][builders]")
{
	const Descriptor flag = boolRow("k").field(COREAPI_NO_FIELD);
	CHECK(flag.type == ValueType::Bool);
	CHECK(flag.min == 0);
	CHECK(flag.max == 1);
	CHECK(flag.default_string == NULL);

	const Descriptor choice = enumRow("k").field(COREAPI_NO_FIELD);
	CHECK(choice.type == ValueType::Enum);
	CHECK(choice.max == 0);

	const Descriptor words = textRow("k").defaultValue("").field(COREAPI_NO_FIELD);
	CHECK(words.type == ValueType::String);
	CHECK(words.default_string != NULL);
	CHECK(std::string(words.default_string).empty());
	CHECK(words.default_int == 0);

	// What the field macro names stays unless the row says otherwise, and the row's
	// own test wins over it.
	const Descriptor kept = boolRow("k").field(COREAPI_NUMBER_FIELD_ON(auto_lang, builderBoxHas, NULL));
	CHECK(kept.field.available == builderBoxHas);
	const Descriptor over = boolRow("k").availableIf(builderEntryOffered)
		.field(COREAPI_NUMBER_FIELD_ON(auto_lang, builderBoxHas, NULL));
	CHECK(over.field.available == builderEntryOffered);
	const Descriptor none = boolRow("k").field(COREAPI_NUMBER_FIELD(auto_lang));
	CHECK(none.field.available == NULL);
}

TEST_CASE("the single-bound, unit and default calls each set their own member", "[settingstable][builders]")
{
	const Descriptor number = intRow("builder_number")
		.section("builder")
		.label("builder.label")
		.min(-4)
		.max(40)
		.unit("builder.unit")
		.defaultValue(7L)
		.field(COREAPI_NUMBER_FIELD(auto_lang));
	const Descriptor number_by_position = {
		"builder_number", ValueType::Int, "builder", "builder.label", NULL, -4, 40,
		NULL, 0, 7, NULL, false, false, NULL, 0,
		COREAPI_NUMBER_FIELD(auto_lang), "builder.unit", NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL
	};
	CHECK(sameRowText(number, number_by_position));
	CHECK(sameDescriptor(withoutText(number), withoutText(number_by_position)));

	const Descriptor words = textRow("builder_text")
		.section("builder")
		.label("builder.label")
		.defaultValue("fallback")
		.field(COREAPI_TEXT_FIELD(language));
	const Descriptor words_by_position = {
		"builder_text", ValueType::String, "builder", "builder.label", NULL, 0, 0,
		NULL, 0, 0, "fallback", false, false, NULL, 0,
		COREAPI_TEXT_FIELD(language), NULL, NULL, NULL, NULL, NULL, NULL, false, NULL, NULL, NULL
	};
	CHECK(sameRowText(words, words_by_position));
	CHECK(sameDescriptor(withoutText(words), withoutText(words_by_position)));
}

/* A section every row has: a row built without the call would compile and carry
   none. A label is absent on purpose for most of what the settings file holds, no
   screen naming them, so what is held is the part that cannot be on purpose: a row
   that offers a hint or labels its choices has a name to go with it. */
TEST_CASE("every shipped row names a section, and a row with a hint names a label", "[settingstable][builders]")
{
	size_t rows = 0;
	for (size_t i = 0; i < settingsTableCount(); ++i)
	{
		const Descriptor &d = settingsTable()[i];
		INFO("row " << d.key);
		CHECK(d.section != NULL);
		if (d.hint_key != NULL)
			CHECK(d.label_key != NULL);
		++rows;
	}
	CHECK(rows > 0);
}

/* The parental screen explains each of its choices in the hint of the row, and
   the hint is what the web UI and a model read with the row: one left without
   shows there as a bare name, and these are the choices that reverse or switch
   off what a lock does. */
TEST_CASE("every parental row a screen shows carries its hint", "[settingstable][parental]")
{
	static const struct { const char *key; const char *hint; } kExpected[] = {
		{ "parentallock_prompt", "menu.hint_parentallock_prompt" },
		{ "parentallock_lockage", "menu.hint_parentallock_lockage" },
		{ "parentallock_defaultlocked", "menu.hint_parentallock_bouquetmode" },
		{ "parentallock_zaptime", "menu.hint_parentallock_zaptime" },
		{ "parentallock_pincode", "menu.hint_parentallock_changepin" },
	};
	size_t found = 0;
	for (size_t i = 0; i < settingsTableCount(); ++i)
	{
		const Descriptor &d = settingsTable()[i];
		for (size_t e = 0; e < sizeof(kExpected) / sizeof(kExpected[0]); ++e)
		{
			if (std::string(d.key) != kExpected[e].key)
				continue;
			INFO("row " << d.key);
			++found;
			REQUIRE(d.hint_key != NULL);
			CHECK(std::string(d.hint_key) == kExpected[e].hint);
		}
	}
	CHECK(found == sizeof(kExpected) / sizeof(kExpected[0]));
}

/* The unit a number is shown with is part of what the row says, as its bounds
   are. Only a whole number has one, and a row names a unit or a format and never
   both. The names are held to the catalog by check-locale-catalog.sh; what is held
   here is which row carries which, since a row left without its unit would show a
   bare number on every screen that draws it. */
TEST_CASE("every number row that shows a unit says which, and nothing else carries one", "[settingstable][units]")
{
	static const struct { const char *key; const char *unit; } kExpected[] = {
		{ "audio_volume_percent_ac3", "unit.short.percent" },
		{ "audio_volume_percent_pcm", "unit.short.percent" },
		{ "picviewer_slide_time", "unit.short.second" },
		{ "repeat_genericblocker", "unit.short.millisecond" },
		{ "repeat_blocker", "unit.short.millisecond" },
		{ "longkeypress_duration", "unit.short.millisecond" },
		{ "movieplayer_bisection_jump", "unit.short.minute" },
		{ "record_hours", "unit.short.hour" },
		{ "recording_fill_warning", "unit.short.percent" },
		// The two the table carries only where the settings struct has the fields.
#if HAVE_ARM_HARDWARE || HAVE_MIPS_HARDWARE
		{ "recording_bufsize", "unit.short.megabyte" },
		{ "recording_bufsize_dmx", "unit.short.megabyte" },
#endif
		// The CI clock, where it is a number and not the named steps of ARM and MIPS.
#if !HAVE_ARM_HARDWARE && !HAVE_MIPS_HARDWARE
		{ "ci_clock_0", "unit.short.megahertz" },
		{ "ci_clock_1", "unit.short.megahertz" },
		{ "ci_clock_2", "unit.short.megahertz" },
		{ "ci_clock_3", "unit.short.megahertz" },
#endif
		{ "zapto_pre_time", "unit.short.minute" },
		{ "record_safety_time_before", "unit.short.minute" },
		{ "record_safety_time_after", "unit.short.minute" },
		{ "timeshift_hours", "unit.short.hour" },
		{ "timeshift_auto", "unit.short.second" },
		{ "shutdown_count", "unit.short.minute" },
		{ "shutdown_min", "unit.short.minute" },
		{ "adzap_zapBackPeriod", "unit.short.second" },
		{ "epg_extendedcache_time", "unit.short.hour" },
		{ "epg_old_events", "unit.short.hour" },
		{ "font_scaling_x", "unit.short.percent" },
		{ "font_scaling_y", "unit.short.percent" },
		{ "screensaver_delay", "unit.short.minute" },
		{ "screensaver_timeout", "unit.short.second" },
		{ "progressbar_timescale_red", "unit.short.percent" },
		{ "progressbar_timescale_green", "unit.short.percent" },
		{ "progressbar_timescale_yellow", "unit.short.percent" },
		// The display times of the screens, one row to each element of the timing array.
		{ "timing.menu", "unit.short.second" },
		{ "timing.chanlist", "unit.short.second" },
		{ "timing.epg", "unit.short.second" },
		{ "timing.volumebar", "unit.short.second" },
		{ "timing.filebrowser", "unit.short.second" },
		{ "timing.numericzap", "unit.short.second" },
		{ "timing.popup_messages", "unit.short.second" },
		{ "timing.static_messages", "unit.short.second" },
		{ "timing.infobar_tv", "unit.short.second" },
		{ "timing.infobar_radio", "unit.short.second" },
		{ "timing.infobar_media_audio", "unit.short.second" },
		{ "timing.infobar_media_video", "unit.short.second" },
	};
	const size_t n = sizeof(kExpected) / sizeof(kExpected[0]);

	size_t seen = 0;
	for (size_t i = 0; i < settingsTableCount(); ++i)
	{
		const Descriptor &d = settingsTable()[i];
		INFO("row " << d.key);
		const bool carries = d.unit_key != NULL;
		if (carries)
			CHECK(d.type == ValueType::Int);

		bool listed = false;
		for (size_t j = 0; j < n; ++j)
		{
			if (std::string(d.key) != kExpected[j].key)
				continue;
			listed = true;
			++seen;
			REQUIRE(d.unit_key != NULL);
			CHECK(std::string(d.unit_key) == kExpected[j].unit);
		}
		CHECK(carries == listed);
	}
	CHECK(seen == n);
}

namespace
{
struct TextRuleExpectation
{
	const char *key;
	TextKind    kind;
	size_t      min_length;
	size_t      max_length;
	const char *allowed;
	MustExist   must_exist;
	const char *extensions;
	bool        allow_empty;
};

const char *const kDigits = "0123456789";
const char *const kDigitsSpace = "0123456789 ";

/* Written out from what each screen enforces, not read from the rows: the rows
   are what is being held to it. A row that is not listed here has no rule. */
const TextRuleExpectation kTextRules[] = {
	{ "language", TextKind::NameFromList, 0, 0, NULL, MustExist::No, NULL, false },
	{ "timezone", TextKind::NameFromList, 0, 0, NULL, MustExist::No, NULL, false },
	{ "startchanneltv_id", TextKind::Plain, 1, 16, "0123456789abcdefABCDEF", MustExist::No, NULL, false },
	{ "startchannelradio_id", TextKind::Plain, 1, 16, "0123456789abcdefABCDEF", MustExist::No, NULL, false },
	{ "livestreamScriptPath", TextKind::Directory, 0, 0, NULL, MustExist::No, NULL, false },
	{ "last_webtv_dir", TextKind::Directory, 0, 0, NULL, MustExist::No, NULL, false },
	{ "last_webradio_dir", TextKind::Directory, 0, 0, NULL, MustExist::No, NULL, false },
	{ "lcd_dim_time", TextKind::NumberAsText, 0, 3, kDigitsSpace, MustExist::No, NULL, false },
	{ "glcd_logodir", TextKind::Directory, 0, 0, NULL, MustExist::No, NULL, false },
	{ "glcd_brightness_dim_time", TextKind::NumberAsText, 0, 5, kDigitsSpace, MustExist::No, NULL, false },
	{ "lcd4l_logodir", TextKind::Directory, 0, 0, NULL, MustExist::No, NULL, false },
	{ "glcd_theme_name", TextKind::NameFromList, 0, 0, NULL, MustExist::No, NULL, false },
	{ "epg_dir", TextKind::Directory, 0, 0, NULL, MustExist::YesNotTmpfs, NULL, false },
	{ "tmdb_api_key", TextKind::Plain, 0, 32, NULL, MustExist::No, NULL, false },
	{ "omdb_api_key", TextKind::Plain, 0, 8, NULL, MustExist::No, NULL, false },
	{ "shoutcast_dev_id", TextKind::Plain, 0, 16, NULL, MustExist::No, NULL, false },
	{ "youtube_api_key", TextKind::Plain, 0, 39, NULL, MustExist::No, NULL, false },
	{ "plugin_hdd_dir", TextKind::Directory, 0, 0, NULL, MustExist::No, NULL, false },
	{ "movieplayer_plugin", TextKind::NameFromList, 0, 0, NULL, MustExist::No, NULL, false },
	{ "personalize_pincode", TextKind::Pin, 4, 4, kDigits, MustExist::No, NULL, false },
	{ "plugins_disabled", TextKind::PathList, 0, 0, NULL, MustExist::No, NULL, false },
	{ "plugins_game", TextKind::PathList, 0, 0, NULL, MustExist::No, NULL, false },
	{ "plugins_lua", TextKind::PathList, 0, 0, NULL, MustExist::No, NULL, false },
	{ "plugins_python", TextKind::PathList, 0, 0, NULL, MustExist::No, NULL, false },
	{ "plugins_shell", TextKind::PathList, 0, 0, NULL, MustExist::No, NULL, false },
	{ "plugins_tool", TextKind::PathList, 0, 0, NULL, MustExist::No, NULL, false },
	{ "backup_dir", TextKind::Directory, 0, 0, NULL, MustExist::No, NULL, false },
	{ "ifname", TextKind::NameFromList, 0, 0, NULL, MustExist::No, NULL, false },
	{ "network_ntpserver", TextKind::Host, 0, 0, NULL, MustExist::No, NULL, false },
	{ "network_ntprefresh", TextKind::NumberAsText, 0, 3, kDigitsSpace, MustExist::No, NULL, false },
	{ "softupdate_proxyserver", TextKind::Host, 0, 0, NULL, MustExist::No, NULL, false },
	{ "font_file", TextKind::File, 0, 0, NULL, MustExist::Yes, "ttf", false },
	{ "font_file_monospace", TextKind::File, 0, 0, NULL, MustExist::Yes, "ttf", false },
	{ "logo_hdd_dir", TextKind::Directory, 0, 0, NULL, MustExist::No, NULL, false },
	{ "screenshot_dir", TextKind::Directory, 0, 0, NULL, MustExist::YesNotTmpfs, NULL, false },
	{ "screensaver_dir", TextKind::Directory, 0, 0, NULL, MustExist::No, NULL, false },
	{ "theme_name", TextKind::NameFromList, 0, 0, NULL, MustExist::No, NULL, false },
	{ "parentallock_pincode", TextKind::Pin, 4, 4, kDigits, MustExist::No, NULL, false },
	{ "network_nfs_audioplayerdir", TextKind::Directory, 0, 0, NULL, MustExist::Yes, NULL, false },
	{ "network_nfs_streamripperdir", TextKind::Directory, 0, 0, NULL, MustExist::Yes, NULL, false },
	{ "network_nfs_picturedir", TextKind::Directory, 0, 0, NULL, MustExist::Yes, NULL, false },
	{ "subs_charset", TextKind::NameFromList, 0, 0, NULL, MustExist::No, NULL, false },
	{ "network_nfs_recordingdir", TextKind::Directory, 0, 0, NULL, MustExist::YesNotTmpfs, NULL, false },
	{ "timeshiftdir", TextKind::Directory, 0, 0, NULL, MustExist::YesNotTmpfs, NULL, true },
	{ "network_nfs_moviedir", TextKind::Directory, 0, 0, NULL, MustExist::No, NULL, false },
	{ "softupdate_url_file", TextKind::File, 0, 0, NULL, MustExist::Yes, "conf,urls", false },
	{ "update_dir", TextKind::Directory, 0, 0, NULL, MustExist::YesNotFlash, NULL, false },
	{ "update_dir_opkg", TextKind::Directory, 0, 0, NULL, MustExist::Yes, NULL, false },
	{ "weather_api_key", TextKind::Plain, 0, 32, NULL, MustExist::No, NULL, false },
	{ "weather_postalcode", TextKind::Plain, 0, 5, "0123456789. ", MustExist::No, NULL, false }
};

bool sameText(const char *a, const char *b)
{
	return (a == NULL) == (b == NULL) && (a == NULL || std::string(a) == b);
}
} // namespace

TEST_CASE("every String row holds the rule its screen enforces", "[settingstable][textrules]")
{
	size_t ruled = 0;
	for (size_t i = 0; i < settingsTableCount(); ++i)
	{
		const Descriptor &d = settingsTable()[i];
		if (d.type != ValueType::String)
			continue;
		INFO("row " << d.key);
		const TextRuleExpectation *want = NULL;
		for (size_t e = 0; e < sizeof(kTextRules) / sizeof(kTextRules[0]); ++e)
		{
			if (std::string(kTextRules[e].key) == d.key)
				want = &kTextRules[e];
		}
		if (want == NULL)
		{
			CHECK(d.text == NULL);
			continue;
		}
		REQUIRE(d.text != NULL);
		CHECK(d.text->kind == want->kind);
		CHECK(d.text->min_length == want->min_length);
		CHECK(d.text->max_length == want->max_length);
		CHECK(sameText(d.text->allowed, want->allowed));
		CHECK(d.text->must_exist == want->must_exist);
		CHECK(sameText(d.text->extensions, want->extensions));
		CHECK(d.text->allow_empty == want->allow_empty);
		++ruled;
	}
	/* Some listed rows belong to hardware this build leaves out, so the count of
	   rows compared is held by the counts file and not by the length of the list:
	   a renamed row drops out of the number and fails there. */
	recordCount("text rules compared against a screen", ruled);
}
