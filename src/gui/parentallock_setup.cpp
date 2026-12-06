/*
	$port: parentallock_setup.cpp,v 1.4 2010/10/01 15:59:10 tuxbox-cvs Exp $

	parentallock setup implementation - Neutrino-GUI

	Copyright (C) 2001 Steffen Hehn 'McClean'
	and some other guys
	Homepage: http://dbox.cyberphoria.org/

	Copyright (C) 2009 T. Graf 'dbt'
	Homepage: http://www.dbox2-tuning.net/

	License: GPL

	This program is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.

	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with this program; if not, write to the 
	Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
	Boston, MA  02110-1301, USA.

*/

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif


#include "parentallock_setup.h"

#include <gui/widget/icons.h>
#include <gui/widget/msgbox.h>
#include <gui/widget/settingactive.h>
#include <gui/widget/settingitem.h>
#include <gui/widget/stringinput.h>


#include <system/debug.h>

#include <coreapi/base/apply.h>


//constructor is definied in parentallock_setup.h

CParentalSetup::~CParentalSetup()
{

}

int CParentalSetup::exec(CMenuTarget* parent, const std::string &/*actionKey*/)
{
	dprintf(DEBUG_DEBUG, "init parental setup\n");
	int   res = menu_return::RETURN_REPAINT;

	if (parent)
		parent->hide();

	if (check())
		res = showParentalSetup();

	return res;
}


static void applyRow(const std::string &key)
{
	const coreapi::Status s = coreapi::applyKey(key);
	if (s != coreapi::Status::Ok && s != coreapi::Status::Busy)
		dprintf(DEBUG_NORMAL, "[CParentalSetup] %s: apply failed\n", key.c_str());
}

static bool askBouquetMode()
{
	return ShowMsg(LOCALE_PARENTALLOCK_PARENTALLOCK, g_Locale->getText(LOCALE_PARENTALLOCK_BOUQUETMODE_CONFIRM),
		       CMsgBox::mbrNo, CMsgBox::mbYes | CMsgBox::mbNo) == CMsgBox::mbrYes;
}

bool CParentalSetup::confirmBouquetMode()
{
	keepOrRestore(g_settings.parentallock_defaultlocked, default_locked, "parentallock_defaultlocked",
		      askBouquetMode, applyRow);
	return true;
}

int CParentalSetup::showParentalSetup()
{
	//menue init
	CMenuWidget* plock = new CMenuWidget(LOCALE_MAINSETTINGS_HEAD, NEUTRINO_ICON_LOCK, width, MN_WIDGET_ID_PLOCKSETUP);

	// intros with sub head
	plock->addIntroItems(LOCALE_PARENTALLOCK_PARENTALLOCK);

	addSetting(plock, "parentallock_prompt");
	addSetting(plock, "parentallock_lockage");
	// The switch reverses what every lock does: it is asked about once the row
	// has taken it, and put back on a no.
	CMenuItem *bouquetmode = addSetting(plock, "parentallock_defaultlocked");
	if (bouquetmode != NULL)
	{
		default_locked = g_settings.parentallock_defaultlocked;
		afterApply(bouquetmode, [this]() { return confirmBouquetMode(); });
	}
	addSetting(plock, "parentallock_zaptime");

	addSetting(plock, "parentallock_pincode", true, NULL, CRCInput::RC_nokey, false, false, false,
		   LOCALE_PARENTALLOCK_CHANGEPIN_HINT1);

	int res = plock->exec(NULL, "");
	delete plock;
	return res;
}
