/*
	settings mangaer menue - Neutrino-GUI

	Copyright (C) 2001 Steffen Hehn 'McClean'
	and some other guys
	Homepage: http://dbox.cyberphoria.org/

	Copyright (C) 2011 T. Graf 'dbt'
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
	along with this program; if not, write to the Free Software
	Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.

*/

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <global.h>
#include <neutrino.h>
#include <neutrino_menue.h>

#include <gui/settings_manager.h>
#include <gui/filebrowser.h>
#include <gui/widget/msgbox.h>
#include <gui/widget/hintbox.h>
#include <gui/widget/stringinput.h>
#include <gui/widget/keyboard_input.h>

#include <coreapi/base/apply.h>
#include <coreapi/settings/menuspec.h>
#include <coreapi/settings/settings.h>
#include <gui/keybind_setup.h>
#include <gui/videosettings.h>
#include <gui/widget/settingactive.h>
#include <gui/widget/settingitem.h>

#include <driver/display.h>
#include <driver/screen_max.h>
#include <system/helpers.h>
#include <system/debug.h>

#include <sys/vfs.h>

CSettingsManager::CSettingsManager(int wizard_mode)
{
	width = 40;
	is_wizard = wizard_mode;
}


CSettingsManager::~CSettingsManager()
{
}

void CSettingsManager::replaceFromMenu(const std::function<void()> &replace)
{
	/* The remote control first: a question nobody can answer with the remote times out
	   and puts back what it asks about, so the video mode asked after a remote that
	   does not work would go back too. A box whose receiver cannot be programmed has
	   nothing to ask about. */
	std::vector<AskedSetting> asked;
	if (coreapi::menuItem("remote_control_hardware").ok())
	{
		AskedSetting remote;
		remote.value = &g_settings.remote_control_hardware;
		remote.key = "remote_control_hardware";
		remote.ask = askKeepRemoteControl;
		asked.push_back(remote);
	}
	AskedSetting mode;
	mode.value = &g_settings.video_Mode;
	mode.key = "video_Mode";
	mode.ask = [](int) { return askKeepVideoMode(); };
	asked.push_back(mode);
	replaceAsking(asked,
		      [&replace]() { coreapi::settings::applyReplaced(replace); },
		      [](const std::string &key)
		      {
			      const coreapi::Status s = coreapi::applyKey(key);
			      if (s != coreapi::Status::Ok && s != coreapi::Status::Busy)
				      dprintf(DEBUG_NORMAL, "[CSettingsManager] %s: apply failed\n", key.c_str());
		      });
}

int CSettingsManager::loadConfig()
{
	int res = menu_return::RETURN_REPAINT;
	CFileBrowser fileBrowser;
	CFileFilter fileFilter;

	fileFilter.addFilter("conf");
	fileBrowser.Filter = &fileFilter;
	if (fileBrowser.exec(g_settings.backup_dir.c_str()) == true)
	{
		writeRow("backup_dir", fileBrowser.getCurrentDir(), true);
		std::string new_config = fileBrowser.getSelectedFile()->Name.c_str();
		/* The file may hold other values for anything, and the groups know how each
		   is put in force. */
		replaceFromMenu([&new_config]() { CNeutrinoApp::getInstance()->loadSetup(new_config.c_str()); });
		dprintf(DEBUG_NORMAL, "[CSettingsManager]\t[%s - %d] load config from %s\n", __func__, __LINE__, new_config.c_str());
	}
	return res;
}

int CSettingsManager::saveConfig()
{
	int res = menu_return::RETURN_REPAINT;
	CFileBrowser fileBrowser;

	std::string dir = g_settings.backup_dir;
	char msgtxt[1024];
	snprintf(msgtxt, sizeof(msgtxt), g_Locale->getText(LOCALE_SETTINGS_BACKUP_DIR), dir.c_str());

	int result = ShowMsg(LOCALE_EXTRA_SAVECONFIG, msgtxt, CMsgBox::mbrYes, CMsgBox::mbYes | CMsgBox::mbNo | CMsgBox::mbCancel);
	if (result == CMsgBox::mbrCancel)
		return res;
	if (result == CMsgBox::mbrNo)
	{
		fileBrowser.Dir_Mode = true;
		if (fileBrowser.exec(dir.c_str()) == true)
		{
			dir = fileBrowser.getSelectedFile()->Name;
			writeRow("backup_dir", dir, true);
		}
		else
			return res;
	}

	std::string fname = "neutrino_" + getBackupSuffix() + ".conf";
	CKeyboardInput * sms = new CKeyboardInput(LOCALE_EXTRA_SAVECONFIG, &fname, 45);
	sms->exec(NULL, "");
	const bool saved = sms->wasSaved();
	delete sms;
	if (!saved)
		return res;

	fname = typedFileName(fname);
	if (fname.empty()) {
		dprintf(DEBUG_NORMAL, "[CSettingsManager]\t[%s - %d] no file name left to save the settings under\n", __func__, __LINE__);
		return res;
	}

	std::string sname = dir + "/" + fname;
	dprintf(DEBUG_NORMAL, "[CSettingsManager]\t[%s - %d] save neutrino settings to %s\n", __func__, __LINE__, sname.c_str());

	CNeutrinoApp::getInstance()->saveSetup(sname.c_str());

	return res;
}

int CSettingsManager::backup()
{
	int res = menu_return::RETURN_REPAINT;
	CFileBrowser fileBrowser;

	std::string dir = g_settings.backup_dir;
	char msgtxt[1024];
	snprintf(msgtxt, sizeof(msgtxt), g_Locale->getText(LOCALE_SETTINGS_BACKUP_DIR), dir.c_str());

	int result = ShowMsg(LOCALE_SETTINGS_BACKUP, msgtxt, CMsgBox::mbrYes, CMsgBox::mbYes | CMsgBox::mbNo | CMsgBox::mbCancel);
	if (result == CMsgBox::mbrCancel)
		return res;
	if (result == CMsgBox::mbrNo)
	{
		fileBrowser.Dir_Mode = true;
		if (fileBrowser.exec(dir.c_str()) == true)
		{
			dir = fileBrowser.getSelectedFile()->Name;
			writeRow("backup_dir", dir, true);
		}
		else
			return res;
	}

	bool saved = false;
	struct statfs s;
	int ret = ::statfs(dir.c_str(), &s);
	if (ret == 0 && s.f_type != 0x72b6L) /*jffs2*/
	{
		CHintBox * hintBox = new CHintBox(LOCALE_MESSAGEBOX_INFO, g_Locale->getText(LOCALE_SETTINGS_BACKUP));
		hintBox->paint();

		std::string backup_sh = find_executable("backup.sh");
		std::string fname = "settings_" + getBackupSuffix(); // file ending is set by backup script;
		dprintf(DEBUG_NORMAL, "[CSettingsManager]\t[%s - %d] executing [%s %s]\n", __func__, __LINE__, backup_sh.c_str(), dir.c_str());
		saved = !backup_sh.empty() &&
			my_system(3, backup_sh.c_str(), dir.c_str(), fname.c_str()) == 0;
		// half an archive is no backup
		if (!saved && !backup_sh.empty())
			unlink((dir + "/" + fname + ".tar.gz").c_str());

		hintBox->hide();
		delete hintBox;
	}
	if (!saved)
		ShowMsg(LOCALE_MESSAGEBOX_ERROR, g_Locale->getText(LOCALE_SETTINGS_BACKUP_FAILED),CMsgBox::mbrBack, CMsgBox::mbBack, NEUTRINO_ICON_ERROR);

	return res;
}

int CSettingsManager::restore()
{
	int res = menu_return::RETURN_REPAINT;
	CFileBrowser fileBrowser;
	CFileFilter fileFilter;

	fileFilter.addFilter("tar");
	fileFilter.addFilter("gz");
	fileBrowser.Filter = &fileFilter;
	if (fileBrowser.exec(g_settings.backup_dir.c_str()) == true)
	{
		writeRow("backup_dir", fileBrowser.getCurrentDir(), true);
		int result = ShowMsg(LOCALE_SETTINGS_RESTORE, g_Locale->getText(LOCALE_SETTINGS_RESTORE_WARN), CMsgBox::mbrNo, CMsgBox::mbYes | CMsgBox::mbNo);
		if(result == CMsgBox::mbrYes)
		{
			std::string restore_sh = find_executable("restore.sh");
			std::string restore_file = fileBrowser.getSelectedFile()->Name;
			dprintf(DEBUG_NORMAL, "[CSettingsManager]\t[%s - %d] executing [%s %s]\n", __func__, __LINE__, restore_sh.c_str(), restore_file.c_str());
			my_system(2, restore_sh.c_str(), restore_file.c_str());
		}
	}
	return res;
}

int CSettingsManager::exec(CMenuTarget* parent, const std::string &actionKey)
{
	dprintf(DEBUG_NORMAL, "[CSettingsManager]\t[%s - %d] actionKey = [%s]\n", __func__, __LINE__, actionKey.c_str());
	int   res = menu_return::RETURN_REPAINT;

	if (parent)
		parent->hide();

	if (actionKey == "loadconfig")
		return loadConfig();
	if (actionKey == "saveconfig")
		return saveConfig();
	if (actionKey == "backup")
		return backup();
	if (actionKey == "restore")
		return restore();

	/* The parental PIN first, unless PINs are never asked: the menu resets the
	   settings, loads and restores them, and each of these can take the lock
	   off. A new box never asks, so its setup wizard passes here; the wizard
	   also opens on one set up long ago whose language file is gone. */
	if (g_settings.parentallock_prompt != PARENTALLOCK_PROMPT_NEVER)
	{
		const int pin = askParentalPin(LOCALE_PARENTALLOCK_SETTINGS_PIN_HINT);
		if (pin != menu_return::RETURN_NONE)
			return pin;
	}

	res = is_wizard ? showMenu_wizard() : showMenu();

	return res;
}

//use a own small menu for start_wizard, because i don't want to fiddle around the easymenu code
int CSettingsManager::showMenu_wizard()
{
	printf("[neutrino] CSettingsManager call %s...\n", __FUNCTION__);

	CMenuWidget * mset = new CMenuWidget(LOCALE_MAINSETTINGS_HEAD, NEUTRINO_ICON_SETTINGS, width, MN_WIDGET_ID_SETTINGS_MNGR);
	mset->setWizardMode(is_wizard);
	mset->addIntroItems(LOCALE_MAINSETTINGS_MANAGE);

	CMenuForwarder * mf;

	mf = new CMenuForwarder(LOCALE_EXTRA_LOADCONFIG, true, NULL, this, "loadconfig", CRCInput::RC_red);
	mf->setHint(NEUTRINO_ICON_HINT_LOAD, LOCALE_MENU_HINT_LOAD);
	mset->addItem(mf);

	mf = new CMenuForwarder(LOCALE_SETTINGS_RESTORE, true, NULL, this, "restore", CRCInput::RC_green);
	mf->setHint(NEUTRINO_ICON_HINT_RESTORE, LOCALE_MENU_HINT_RESTORE);
	mset->addItem(mf);

	int res = mset->exec(NULL, "");
	delete mset;
	return res;
}

int CSettingsManager::showMenu()
{
	printf("[neutrino] CSettingsManager call %s...\n", __FUNCTION__);

	CDataResetNotifier * resetNotifier = new CDataResetNotifier();

	CMenuWidget * mset = new CMenuWidget(LOCALE_MAINSETTINGS_HEAD, NEUTRINO_ICON_SETTINGS, width, MN_WIDGET_ID_SETTINGS_MNGR);
	mset->addIntroItems(LOCALE_MAINSETTINGS_MANAGE);

	CMenuForwarder * mf;
	mf = new CMenuForwarder(LOCALE_RESET_SETTINGS, true, NULL, resetNotifier, "settings");
	mf->setHint(NEUTRINO_ICON_HINT_RESET, LOCALE_MENU_HINT_RESET);
	mset->addItem(mf);

	mset->addItem(GenericMenuSeparatorLine);

	mf = new CMenuForwarder(LOCALE_EXTRA_SAVECONFIG, true, NULL, this, "saveconfig", CRCInput::RC_red);
	mf->setHint(NEUTRINO_ICON_HINT_SAVEAS, LOCALE_MENU_HINT_SAVEAS);
	mset->addItem(mf);

	mf = new CMenuForwarder(LOCALE_EXTRA_LOADCONFIG, true, NULL, this, "loadconfig", CRCInput::RC_green);
	mf->setHint(NEUTRINO_ICON_HINT_LOAD, LOCALE_MENU_HINT_LOAD);
	mset->addItem(mf);

	mset->addItem(GenericMenuSeparatorLine);

	mf = new CMenuForwarder(LOCALE_SETTINGS_BACKUP, true, NULL, this, "backup",  CRCInput::RC_yellow);
	mf->setHint(NEUTRINO_ICON_HINT_BACKUP, LOCALE_MENU_HINT_BACKUP);
	mset->addItem(mf);

	mf = new CMenuForwarder(LOCALE_SETTINGS_RESTORE, true, NULL, this, "restore", CRCInput::RC_blue);
	mf->setHint(NEUTRINO_ICON_HINT_RESTORE, LOCALE_MENU_HINT_RESTORE);
	mset->addItem(mf);

	mset->addItem(GenericMenuSeparatorLine);
	mf = new CMenuForwarder(LOCALE_RESET_ALL, true, NULL, resetNotifier, "all", CRCInput::RC_standby);
	mf->setHint(NEUTRINO_ICON_HINT_FACTORY, LOCALE_MENU_HINT_FACTORY);
	mset->addItem(mf);

	int res = mset->exec(NULL, "");
	delete resetNotifier;
	delete mset;
	return res;
}
