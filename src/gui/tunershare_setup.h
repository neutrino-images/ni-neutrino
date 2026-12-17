/*
 * tunershare_setup.h - menu of tuner sharing between receivers in the LAN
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

#ifndef __gui_tunershare_setup_h__
#define __gui_tunershare_setup_h__

#include <gui/widget/menue.h>

#include <map>
#include <string>

class CTunerShareSetup : public CMenuTarget, CChangeObserver
{
	private:
		int share, use;
		std::string name;
		std::map<int, int> offered;
		bool rebuild;

		int showMenu();
		int showBox(const std::string &id);
		void pair(const std::string &id);

	public:
		CTunerShareSetup();
		int exec(CMenuTarget *parent, const std::string &actionKey);
		bool changeNotify(const neutrino_locale_t OptionName, void *Data);
};

#endif
