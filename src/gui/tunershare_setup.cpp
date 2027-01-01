/*
 * tunershare_setup.cpp - menu of tuner sharing between receivers in the LAN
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
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "tunershare_setup.h"

#include <global.h>
#include <neutrino.h>
#include <gui/widget/icons.h>
#include <gui/widget/menue_options.h>
#include <gui/widget/keyboard_input.h>
#include <gui/widget/stringinput.h>
#include <gui/widget/hintbox.h>
#include <gui/widget/msgbox.h>
#include <zapit/femanager.h>
#include <zapit/getservices.h>
#include <zapit/tunershare.h>

#include <stdio.h>

/* The PIN is read off the other box's TV and valid there for two minutes,
   so the prompt waits as long; it is shown on that TV anyway */
class PairingPinInput : public CPINInput
{
	public:
		PairingPinInput(std::string *value) : CPINInput(LOCALE_TUNERSHARE_PIN, value, 6, LOCALE_TUNERSHARE_PIN_HINT)
		{
			setTimeoutSec(120);
			setMasked(false);
		}
};

CTunerShareSetup::CTunerShareSetup() : share(0), use(1), rebuild(false)
{
}

static std::string tunerLetter(int n)
{
	return std::string(1, (char)('A' + n));
}

/* "hd60 (evo)": the name and the software the box runs, if not neutrino */
static std::string boxLabel(const std::string &name, const std::string &system)
{
	return system.empty() || system == "neutrino" ? name : name + " (" + system + ")";
}

/* a box that is not there: grey, but it can be selected (to unpair it), and
   the selected one is painted as any other */
class CMenuOfflineBox : public CMenuForwarder
{
	public:
		CMenuOfflineBox(const std::string &Text, const char *Option, CMenuTarget *Target, const char *ActionKey)
			: CMenuForwarder(Text, true, Option, Target, ActionKey) {}
		int paint(bool selected = false)
		{
			inert = !selected;
			return CMenuForwarder::paint(selected);
		}
};

static std::string formatted(neutrino_locale_t l, const std::string &a)
{
	char buf[512];
	snprintf(buf, sizeof(buf), g_Locale->getText(l), a.c_str());
	return buf;
}

/* a box that is not heard: off, or on with its other system (or a new id) */
static std::string offlineText(const std::string &system, const std::string &running)
{
	if (running.empty())
		return g_Locale->getText(LOCALE_TUNERSHARE_OFFLINE);
	if (running == system)
		return g_Locale->getText(LOCALE_TUNERSHARE_RUNS_ID);
	return formatted(LOCALE_TUNERSHARE_RUNS_SYSTEM, running);
}

/* "DVB-S2 19.2E 13.0E, free". Options of forwarders go in as char *: a
   std::string one is kept by reference */
static std::string describe(const CTunerShare::Tuner &t)
{
	std::string s;
	for (size_t i = 0; i < t.types.size(); i++)
		s += (i ? "/" : "") + t.types[i];
	for (size_t i = 0; i < t.satellites.size() && i < 4; i++)
		s += " " + CServiceManager::getInstance()->GetSatelliteName(t.satellites[i]);
	if (t.satellites.size() > 4)
		s += " ...";
	s += std::string(", ") + g_Locale->getText(t.free ? LOCALE_TUNERSHARE_FREE : LOCALE_TUNERSHARE_BUSY);
	return s;
}

int CTunerShareSetup::exec(CMenuTarget *parent, const std::string &actionKey)
{
	CTunerShare *ts = CTunerShare::getInstance();
	if (actionKey == "refresh") {
		rebuild = true;
		return menu_return::RETURN_EXIT;
	}
	if (actionKey.compare(0, 4, "box:") == 0) {
		if (parent)
			parent->hide();
		return showBox(actionKey.substr(4));
	}
	if (actionKey.compare(0, 5, "pair:") == 0) {
		pair(actionKey.substr(5));
		rebuild = true;
		return menu_return::RETURN_EXIT;
	}
	if (actionKey.compare(0, 7, "unpair:") == 0) {
		ts->unpair(actionKey.substr(7));
		rebuild = true;
		return menu_return::RETURN_EXIT;
	}
	if (actionKey.compare(0, 7, "client:") == 0) {
		std::string id = actionKey.substr(7), cname = id;
		std::vector<CTunerShare::Client> clients = ts->getClients();
		for (size_t i = 0; i < clients.size(); i++)
			if (clients[i].id == id)
				cname = boxLabel(clients[i].name, clients[i].system);
		if (ShowMsg(LOCALE_TUNERSHARE_HEAD, formatted(LOCALE_TUNERSHARE_REVOKE_ASK, cname), CMsgBox::mbrNo,
			    CMsgBox::mbYes | CMsgBox::mbNo) == CMsgBox::mbrYes) {
			ts->revokeClient(id);
			rebuild = true;
			return menu_return::RETURN_EXIT;
		}
		return menu_return::RETURN_REPAINT;
	}

	if (parent)
		parent->hide();
	int res;
	do {
		rebuild = false;
		res = showMenu();
	} while (rebuild);
	return res;
}

bool CTunerShareSetup::changeNotify(const neutrino_locale_t OptionName, void *Data)
{
	CTunerShare *ts = CTunerShare::getInstance();
	if (OptionName == LOCALE_TUNERSHARE_SHARE) {
		ts->setShare(share != 0);
		return false;
	}
	if (OptionName == LOCALE_TUNERSHARE_USE) {
		ts->setUse(use != 0);
		return false;
	}
	if (OptionName == LOCALE_TUNERSHARE_NAME) {
		ts->setName(name);
		return false;
	}
	for (std::map<int, int>::iterator it = offered.begin(); it != offered.end(); ++it)
		if (Data == &it->second)
			ts->setOffered(it->first, it->second != 0);
	return false;
}

int CTunerShareSetup::showMenu()
{
	CTunerShare *ts = CTunerShare::getInstance();
	share = ts->getShare();
	use = ts->getUse();
	name = ts->getName();

	CMenuWidget menu(LOCALE_TUNERSHARE_HEAD, NEUTRINO_ICON_SETTINGS, 60);
	menu.addIntroItems();

	CMenuOptionChooser *mc = new CMenuOptionChooser(LOCALE_TUNERSHARE_SHARE, &share, OPTIONS_OFF0_ON1_OPTIONS,
							OPTIONS_OFF0_ON1_OPTION_COUNT, true, this, CRCInput::RC_red);
	mc->setHint("", LOCALE_MENU_HINT_TUNERSHARE_SHARE);
	menu.addItem(mc);

	/* the tuners this box may lend: independent ones */
	offered.clear();
	CFEManager *fem = CFEManager::getInstance();
	for (int i = 0; i < fem->getFrontendCount(); i++) {
		CFrontend *fe = fem->getFE(i);
		if (!fe || fe->getMode() != CFrontend::FE_MODE_INDEPENDENT)
			continue;
		offered[fe->getNumber()] = ts->getOffered(fe->getNumber());
	}
	for (std::map<int, int>::iterator it = offered.begin(); it != offered.end(); ++it) {
		CFrontend *fe = NULL;
		for (int i = 0; i < fem->getFrontendCount(); i++)
			if (fem->getFE(i) && fem->getFE(i)->getNumber() == it->first)
				fe = fem->getFE(i);
		std::string label = std::string(g_Locale->getText(LOCALE_TUNERSHARE_OFFER)) + " " + tunerLetter(it->first) +
				    (fe ? std::string(": ") + fe->getName() : std::string());
		mc = new CMenuOptionChooser(label, &it->second, OPTIONS_OFF0_ON1_OPTIONS, OPTIONS_OFF0_ON1_OPTION_COUNT, true, this);
		mc->setHint("", LOCALE_MENU_HINT_TUNERSHARE_OFFER);
		menu.addItem(mc);
	}

	const bool lend_only = CTunerShare::lendOnly();
	if (!lend_only) {
		bool vt = ts->haveVTuners();
		mc = new CMenuOptionChooser(LOCALE_TUNERSHARE_USE, &use, OPTIONS_OFF0_ON1_OPTIONS, OPTIONS_OFF0_ON1_OPTION_COUNT, vt,
					    this, CRCInput::RC_green);
		mc->setHint("", vt ? LOCALE_MENU_HINT_TUNERSHARE_USE : LOCALE_TUNERSHARE_NO_VTUNER);
		menu.addItem(mc);
	}

	CKeyboardInput name_input(LOCALE_TUNERSHARE_NAME, &name, 40, this);
	CMenuForwarder *mf = new CMenuForwarder(LOCALE_TUNERSHARE_NAME, true, name, &name_input, NULL, CRCInput::RC_yellow);
	mf->setHint("", LOCALE_MENU_HINT_TUNERSHARE_NAME);
	menu.addItem(mf);

	mf = new CMenuForwarder(LOCALE_TUNERSHARE_REFRESH, true, NULL, this, "refresh", CRCInput::RC_blue);
	mf->setHint("", LOCALE_MENU_HINT_TUNERSHARE_REFRESH);
	menu.addItem(mf);

	/* other boxes: listed to pair with them and use their tuners; a box
	   that only lends has those it lends to */
	std::vector<CTunerShare::Box> boxes = ts->getBoxes();
	if (lend_only)
		for (size_t i = boxes.size(); i-- > 0;)
			if (!boxes[i].client)
				boxes.erase(boxes.begin() + i);
	if (!lend_only || !boxes.empty())
		menu.addItem(new CMenuSeparator(CMenuSeparator::LINE | CMenuSeparator::STRING, LOCALE_TUNERSHARE_BOXES));
	std::vector<CTunerShare::Client> clients = ts->getClients();
	std::vector<std::string> keys;
	keys.reserve(boxes.size());
	std::vector<std::string> labels;
	labels.reserve(boxes.size());
	for (size_t i = 0; i < boxes.size(); i++) {
		const CTunerShare::Box &b = boxes[i];
		/* a pairing has a direction: the arrow is the way the tuners go,
		   "<-" to this box (ASCII, neutrino.ttf has no arrows) */
		std::string text = g_Locale->getText(!b.compatible ? LOCALE_TUNERSHARE_INCOMPATIBLE :
						     b.paired || b.client ? LOCALE_TUNERSHARE_PAIRED : LOCALE_TUNERSHARE_NOT_PAIRED);
		if (b.compatible && (b.paired || b.client))
			text += !b.client ? " <-" : !b.paired ? " ->" : " <->";
		if (!b.online)
			text = offlineText(b.system, b.running) + ", " + text;
		keys.push_back("box:" + b.id);
		labels.push_back(boxLabel(b.name.empty() ? b.id : b.name, b.system) + (b.address.empty() ? "" : ", " + b.address));
		if (b.online)
			mf = new CMenuForwarder(labels.back(), true, text.c_str(), this, keys.back().c_str());
		else
			mf = new CMenuOfflineBox(labels.back(), text.c_str(), this, keys.back().c_str());
		mf->setHint("", LOCALE_MENU_HINT_TUNERSHARE_BOX);
		menu.addItem(mf);
	}
	if (!lend_only && boxes.empty())
		menu.addItem(new CMenuForwarder(LOCALE_TUNERSHARE_NONE, false));

	/* remote tuners in use here */
	std::vector<CTunerShare::Remote> remotes = ts->getRemotes();
	if (!remotes.empty()) {
		menu.addItem(new CMenuSeparator(CMenuSeparator::LINE | CMenuSeparator::STRING, LOCALE_TUNERSHARE_REMOTES));
		for (size_t i = 0; i < remotes.size(); i++)
			menu.addItem(new CMenuForwarder(std::string("Tuner ") + tunerLetter(remotes[i].frontend) + ": " + remotes[i].box_name,
						false, g_Locale->getText(remotes[i].active ? LOCALE_TUNERSHARE_ACTIVE : LOCALE_TUNERSHARE_FREE)));
	}

	/* own tuners other boxes have at the moment */
	bool first = true;
	for (size_t i = 0; i < clients.size(); i++)
		for (size_t t = 0; t < clients[i].tuners.size(); t++) {
			if (first)
				menu.addItem(new CMenuSeparator(CMenuSeparator::LINE | CMenuSeparator::STRING, LOCALE_TUNERSHARE_CLIENTS));
			first = false;
			menu.addItem(new CMenuForwarder(std::string("Tuner ") + tunerLetter(clients[i].tuners[t]) + ": " +
							boxLabel(clients[i].name, clients[i].system), false, clients[i].address.c_str()));
		}

	return menu.exec(NULL, "");
}

int CTunerShareSetup::showBox(const std::string &id)
{
	CTunerShare *ts = CTunerShare::getInstance();
	std::vector<CTunerShare::Box> boxes = ts->getBoxes();
	CTunerShare::Box b;
	bool found = false;
	for (size_t i = 0; i < boxes.size(); i++)
		if (boxes[i].id == id) {
			b = boxes[i];
			found = true;
		}
	if (!found)
		return menu_return::RETURN_REPAINT;

	CMenuWidget menu(boxLabel(b.name.empty() ? b.id : b.name, b.system), NEUTRINO_ICON_SETTINGS, 50);
	menu.addIntroItems();
	if (!b.model.empty())
		menu.addItem(new CMenuForwarder(b.model, false, b.address.c_str()));
	if (!b.version.empty())
		menu.addItem(new CMenuForwarder(b.version, false));
	bool compatible = b.compatible;
	std::string update;
	if (!compatible) {
		/* the one whose best version the other no longer speaks */
		update = b.update_self ? std::string(g_Locale->getText(LOCALE_TUNERSHARE_UPDATE_SELF)) :
			 formatted(LOCALE_TUNERSHARE_UPDATE_OTHER, b.name.empty() ? b.id : b.name);
		menu.addItem(new CMenuForwarder(LOCALE_TUNERSHARE_INCOMPATIBLE, false, update.c_str()));
	}
	if (b.online && compatible && !b.share)
		menu.addItem(new CMenuForwarder(LOCALE_TUNERSHARE_NO_SHARE, false));
	for (size_t i = 0; i < b.tuners.size(); i++)
		menu.addItem(new CMenuForwarder("Tuner " + tunerLetter(b.tuners[i].number) +
					(b.tuners[i].name.empty() ? std::string() : ": " + b.tuners[i].name), false, describe(b.tuners[i]).c_str()));
	menu.addItem(GenericMenuSeparatorLine);

	std::string pair_key = "pair:" + id, unpair_key = "unpair:" + id, client_key = "client:" + id;
	int box_use = b.use;
	CMenuForwarder *mf;
	if (CTunerShare::lendOnly()) {
		/* nothing to use here */
	} else if (!b.paired) {
		mf = new CMenuForwarder(LOCALE_TUNERSHARE_PAIR, b.online && b.share && compatible, NULL, this, pair_key.c_str(), CRCInput::RC_red);
		mf->setHint("", LOCALE_MENU_HINT_TUNERSHARE_PAIR);
		menu.addItem(mf);
	} else {
		CMenuOptionChooser *mc = new CMenuOptionChooser(LOCALE_TUNERSHARE_USE_BOX, &box_use, OPTIONS_OFF0_ON1_OPTIONS,
								OPTIONS_OFF0_ON1_OPTION_COUNT, true, NULL, CRCInput::RC_green);
		mc->setHint("", LOCALE_MENU_HINT_TUNERSHARE_USE_BOX);
		menu.addItem(mc);
		mf = new CMenuForwarder(LOCALE_TUNERSHARE_PAIR, b.online && b.share && compatible, NULL, this, pair_key.c_str(), CRCInput::RC_yellow);
		mf->setHint("", LOCALE_MENU_HINT_TUNERSHARE_PAIR);
		menu.addItem(mf);
		mf = new CMenuForwarder(LOCALE_TUNERSHARE_UNPAIR, true, NULL, this, unpair_key.c_str(), CRCInput::RC_red);
		mf->setHint("", LOCALE_MENU_HINT_TUNERSHARE_UNPAIR);
		menu.addItem(mf);
	}
	if (b.client) {
		mf = new CMenuForwarder(LOCALE_TUNERSHARE_REVOKE, true, NULL, this, client_key.c_str());
		mf->setHint("", LOCALE_MENU_HINT_TUNERSHARE_CLIENT);
		menu.addItem(mf);
	}
	int res = menu.exec(NULL, "");
	if (b.paired && box_use != (int)b.use)
		ts->setBoxUse(id, box_use != 0);
	return rebuild ? (int)menu_return::RETURN_EXIT : res;
}

void CTunerShareSetup::pair(const std::string &id)
{
	CTunerShare *ts = CTunerShare::getInstance();
	std::string err, box_name = id;
	std::vector<CTunerShare::Box> boxes = ts->getBoxes();
	for (size_t i = 0; i < boxes.size(); i++)
		if (boxes[i].id == id && !boxes[i].name.empty())
			box_name = boxes[i].name;
	bool ok;
	{
		CHintBox hint(LOCALE_TUNERSHARE_HEAD, formatted(LOCALE_TUNERSHARE_PAIR_ASKING, box_name).c_str());
		hint.paint();
		ok = ts->requestPairing(id, err);
		hint.hide();
	}
	if (!ok) {
		ShowMsg(LOCALE_TUNERSHARE_HEAD, formatted(LOCALE_TUNERSHARE_PAIR_FAILED, err), CMsgBox::mbrBack, CMsgBox::mbBack,
			NEUTRINO_ICON_ERROR);
		return;
	}
	std::string pin;
	PairingPinInput pin_input(&pin);
	pin_input.exec(NULL, "");
	std::string digits;
	for (size_t i = 0; i < pin.size(); i++)
		if (pin[i] >= '0' && pin[i] <= '9')
			digits += pin[i];
	if (digits.empty())
		return;
	pin = digits;
	if (ts->completePairing(id, pin, err))
		ShowMsg(LOCALE_TUNERSHARE_HEAD, formatted(LOCALE_TUNERSHARE_PAIR_OK, box_name), CMsgBox::mbrBack, CMsgBox::mbBack,
			NEUTRINO_ICON_INFO);
	else
		ShowMsg(LOCALE_TUNERSHARE_HEAD, formatted(LOCALE_TUNERSHARE_PAIR_FAILED, err), CMsgBox::mbrBack, CMsgBox::mbBack,
			NEUTRINO_ICON_ERROR);
}
