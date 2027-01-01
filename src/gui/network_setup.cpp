/*
	$port: network_setup.cpp,v 1.14 2010/07/01 11:44:19 tuxbox-cvs Exp $

	network setup implementation - Neutrino-GUI

	Copyright (C) 2001 Steffen Hehn 'McClean'
	and some other guys
	Homepage: http://dbox.cyberphoria.org/

	Copyright (C) 2009, 2026 T. Graf 'dbt'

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

#include <algorithm>
#include <vector>

#include "network_setup.h"
#include <gui/proxyserver_setup.h>
#ifdef ENABLE_NI_WEB
#include <gui/webserver_setup.h>
#endif
#include <gui/nfs.h>

#include <gui/widget/icons.h>
#include <gui/widget/buttons.h>
#include <gui/widget/menue_options.h>
#include <gui/widget/settingitem.h>
#include <gui/widget/stringinput.h>
#include <gui/widget/stringinput_ext.h>
#include <gui/widget/keyboard_input.h>
#include <gui/widget/hintbox.h>
#include <gui/widget/msgbox.h>

#include <gui/network_service.h>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include <global.h>
#include <neutrino.h>
#include <neutrino_menue.h>
#include <plugin.h>

#include <driver/screen_max.h>

#include <system/debug.h>
#include <system/helpers.h>

#include <coreapi/network.h>
#include <coreapi/settings/menuspec.h>

#include <libnet.h>
#ifdef ENABLE_BLUETOOTH
#include <gui/bluetooth_setup.h>
#endif
#include <gui/wlan_setup.h>
#include <libconfigfile/configfile.h>

#ifdef ENABLE_NI_WEB
#include <httpd/webconfig.h>
#endif

extern int pinghost(const std::string &hostname, std::string *ip = NULL);

CNetworkSetup::CNetworkSetup(int wizard_mode)
{
	networkConfig = CNetworkConfig::getInstance();

	is_wizard = wizard_mode;
	settings_written = true;
	wlan_item = NULL;
	broadcast_item = NULL;

	width = 40;

	//readNetworkSettings();
}

CNetworkSetup::~CNetworkSetup()
{
	//delete networkConfig;
}

CNetworkSetup *CNetworkSetup::getInstance()
{
	static CNetworkSetup *me = NULL;

	if (!me)
	{
		me = new CNetworkSetup();
		dprintf(DEBUG_NORMAL, "[CNetworkSetup]\t[%s - %d],  Instance created\n", __func__, __LINE__);
	}
	return me;
}

int CNetworkSetup::exec(CMenuTarget *parent, const std::string &actionKey)
{
	int   res = menu_return::RETURN_REPAINT;

	if (parent)
		parent->hide();

	if (actionKey == "networkapply")
	{
		/* what was refused stays in the menu to be corrected */
		if (!applyNetworkSettings())
			return res;
		readNetworkSettings();
		/* what was not written may still have to be restored */
		if (settings_written)
			backupNetworkSettings();
		updateWlan();
		return res;
	}
	else if (actionKey == "networktest")
	{
		testNetworkSettings();
		return res;
	}
	else if (actionKey == "networkshow")
	{
		showCurrentNetworkSettings();
		return res;
	}
	else if (actionKey == "wlan")
	{
		CWlanSetup wlan;
		res = wlan.exec(parent, "");
		refreshNetworkSettings();
		updateWlan();
		return res;
	}
#ifdef ENABLE_BLUETOOTH
	else if (actionKey == "bluetooth")
	{
		CBluetoothSetup bluetooth;
		return bluetooth.exec(parent, "");
	}
#endif
#ifdef ENABLE_GUI_MOUNT
	else if (actionKey == "networkmounts")
	{
		CNETFSMountGui *netfsMountGui = new CNETFSMountGui();
		return showNetworkNFSMounts(netfsMountGui);
		delete netfsMountGui;
	}
#endif
	else if (actionKey == "restore")
	{
		int result =  	ShowMsg(LOCALE_MAINSETTINGS_NETWORK, g_Locale->getText(LOCALE_NETWORKMENU_RESET_SETTINGS_NOW), CMsgBox::mbrNo,
				CMsgBox::mbYes |
				CMsgBox::mbNo,
				NEUTRINO_ICON_QUESTION,
				width);

		if (result ==  CMsgBox::mbrYes)
		{
			restoreNetworkSettings();
			updateWlan();
		}
		return res;
	}

	dprintf(DEBUG_NORMAL, "[CNetworkSetup]\t[%s - %d], init network setup...\n", __func__, __LINE__);
	res = showNetworkSetup();

	return res;
}

void CNetworkSetup::readNetworkSettings()
{
	network_automatic_start = networkConfig->automatic_start;
	network_dhcp 		= networkConfig->inet_static ? NETWORK_DHCP_OFF : NETWORK_DHCP_ON;

	readNetworkAddresses();
	network_hostname	= networkConfig->hostname;
	mac_addr		= networkConfig->mac_addr;
}

void CNetworkSetup::readNetworkAddresses()
{
	network_address		= networkConfig->address;
	network_netmask		= networkConfig->netmask;
	network_broadcast	= networkConfig->broadcast;
	network_nameserver	= networkConfig->nameserver;
	network_gateway		= networkConfig->gateway;
	updateBroadcast();
}

void CNetworkSetup::backupNetworkSettings()
{
	old_network_automatic_start 	= networkConfig->automatic_start;
	old_network_dhcp 		= networkConfig->inet_static ? NETWORK_DHCP_OFF : NETWORK_DHCP_ON;

	old_network_address		= networkConfig->address;
	old_network_netmask		= networkConfig->netmask;
	old_network_broadcast		= networkConfig->broadcast;
	old_network_nameserver		= networkConfig->nameserver;
	old_network_gateway		= networkConfig->gateway;
	old_network_hostname		= networkConfig->hostname;
	old_ifname 			= g_settings.ifname;
	old_mac_addr			= mac_addr;
}

/* Reads the interface again after the wireless menu: another network may have
   another address, and with iwd a setup of its own. What was entered here and
   is not applied yet stays. */
void CNetworkSetup::refreshNetworkSettings()
{
	/* the broadcast is no entry, it follows the address and the netmask */
	const bool entered = networkConfig->canConfigure() &&
		(networkConfig->modified_from_orig() ||
		 network_automatic_start != networkConfig->automatic_start ||
		 network_address != networkConfig->address ||
		 network_netmask != networkConfig->netmask ||
		 network_gateway != networkConfig->gateway ||
		 network_nameserver != networkConfig->nameserver ||
		 network_hostname != networkConfig->hostname);

	networkConfig->readConfig(g_settings.ifname);
	/* an interface that was only chosen is still to be applied */
	if (old_ifname == g_settings.ifname)
		backupNetworkSettings();
	/* with DHCP the addresses are no entries either */
	if (!entered)
		readNetworkSettings();
	else if (network_dhcp == NETWORK_DHCP_ON)
		readNetworkAddresses();

	configEnable.Activate(networkConfig->canConfigure());
	changeNotify(LOCALE_NETWORKMENU_DHCP, NULL);
}

/* with Bluetooth, the 1 opens its menu and the help key tests the network */
#ifdef ENABLE_BLUETOOTH
#define NETWORKTEST_KEY		CRCInput::RC_help
#define NETWORKTEST_ICON	NEUTRINO_ICON_BUTTON_HELP
#else
#define NETWORKTEST_KEY		CRCInput::RC_1
#define NETWORKTEST_ICON	NEUTRINO_ICON_BUTTON_1
#endif

static const struct button_label CNetworkSetupFooterButtons[] =
{
	{ NETWORKTEST_ICON,		LOCALE_NETWORKMENU_TEST },
	{ NEUTRINO_ICON_BUTTON_INFO,	LOCALE_NETWORKMENU_SHOW }
};
#define CNetworkSetupFooterButtonCount (sizeof(CNetworkSetupFooterButtons)/sizeof(CNetworkSetupFooterButtons[0]))

// The interfaces the row offers, none where the box cannot say.
static std::vector<std::string> offeredInterfaces()
{
	std::vector<std::string> names;
	const coreapi::Result<coreapi::MenuItemSpec> row = coreapi::menuItem("ifname");
	if (!row.ok())
		return names;
	for (size_t i = 0; i < row.value().choices.size(); ++i)
		names.push_back(row.value().choices[i].text);
	return names;
}

void CNetworkSetup::setBroadcast(void)
{
	struct in_addr na, nm;
	if (inet_pton(AF_INET, network_address.c_str(), &na) != 1 || inet_pton(AF_INET, network_netmask.c_str(), &nm) != 1)
	{
		network_broadcast = networkConfig->broadcast;
		updateBroadcast();
		return;
	}
	struct in_addr in;
	in.s_addr = na.s_addr | ~nm.s_addr;
	char tmp[40];
	network_broadcast = (inet_ntop(AF_INET, &in, tmp, sizeof(tmp))) ? std::string(tmp) : "0.0.0.0";
	updateBroadcast();
}

/* the rows of the other addresses ask the entry behind them, this one has none
 * and keeps an empty text it was made with */
void CNetworkSetup::updateBroadcast()
{
	broadcast_of = network_address + "/" + network_netmask;
	if (broadcast_item)
		broadcast_item->setOption(network_broadcast);
}

int CNetworkSetup::showNetworkSetup()
{
	const std::vector<std::string> interfaces = offeredInterfaces();
	const int ifcount = (int) interfaces.size();
	const bool managed = CNetworkConfig::systemManaged();

	if (std::find(interfaces.begin(), interfaces.end(), g_settings.ifname) == interfaces.end())
	{
		std::string ifname = g_settings.ifname;
		/* nothing to choose on a managed system, show the interface that is in use */
		bool have_default = getDefaultNetworkInterface(ifname, managed);
		/* the row only persists and announces what differs from the field */
		if (have_default)
			writeRow("ifname", ifname, false);
		else
			setSettingsText(g_settings.ifname, ifname);

		if (!have_default && !managed)
		{
			int sel_res = showInterfaceSelectMenu();
			if (std::find(interfaces.begin(), interfaces.end(), g_settings.ifname) == interfaces.end())
				return sel_res;
		}
	}

	networkConfig->readConfig(g_settings.ifname);
	readNetworkSettings();
	backupNetworkSettings();

	if (managed)
		return showManagedNetworkSetup();

	/* with something else in charge of the interface the menu only shows
	   what is set */
	const bool can_configure = networkConfig->canConfigure();

	//menue init
	CMenuWidget *networkSettings = new CMenuWidget(LOCALE_MAINSETTINGS_HEAD, NEUTRINO_ICON_NETWORK, width, MN_WIDGET_ID_NETWORKSETUP);
	networkSettings->setWizardMode(is_wizard);

	CMenuWidget ntp(LOCALE_MAINSETTINGS_NETWORK, NEUTRINO_ICON_NETWORK, width, MN_WIDGET_ID_NETWORKSETUP_NTP);

	CProxySetup proxy(LOCALE_MAINSETTINGS_NETWORK);
#ifdef ENABLE_NI_WEB
	CWebserverSetup webserver;
#endif
	//CNetworkServiceSetup services;
	CMenuForwarder *mf = NULL;

	//apply button
	CMenuForwarder *m0 = new CMenuForwarder(LOCALE_NETWORKMENU_SETUPNOW, can_configure, NULL, this, "networkapply", CRCInput::RC_red);
	m0->setHint("", LOCALE_MENU_HINT_NET_SETUPNOW);

	//eth id
	CMenuForwarder *mac = new CMenuForwarder("MAC", false, mac_addr);

	//prepare input entries
	CIPInput networkSettings_NetworkIP(LOCALE_NETWORKMENU_IPADDRESS, &network_address, LOCALE_IPSETUP_HINT_1, LOCALE_IPSETUP_HINT_2, this);
	CIPInput networkSettings_NetMask(LOCALE_NETWORKMENU_NETMASK, &network_netmask, LOCALE_IPSETUP_HINT_1, LOCALE_IPSETUP_HINT_2, this);
	CIPInput networkSettings_Gateway(LOCALE_NETWORKMENU_GATEWAY, &network_gateway, LOCALE_IPSETUP_HINT_1, LOCALE_IPSETUP_HINT_2);
	CIPInput networkSettings_NameServer(LOCALE_NETWORKMENU_NAMESERVER, &network_nameserver, LOCALE_IPSETUP_HINT_1, LOCALE_IPSETUP_HINT_2);

	//hostname
	CKeyboardInput networkSettings_Hostname(LOCALE_NETWORKMENU_HOSTNAME, &network_hostname, 0, NULL, NULL, LOCALE_NETWORKMENU_HOSTNAME_HINT1, LOCALE_NETWORKMENU_HOSTNAME_HINT2);

	//auto start
	CMenuOptionChooser *o1 = NULL;
	if (networkConfig->hasAutomaticStart())
	{
		o1 = new CMenuOptionChooser(LOCALE_NETWORKMENU_SETUPONSTARTUP, &network_automatic_start, OPTIONS_OFF0_ON1_OPTIONS, OPTIONS_OFF0_ON1_OPTION_COUNT, can_configure);
		o1->setHint("", LOCALE_MENU_HINT_NET_SETUPONSTARTUP);
	}

	//dhcp
	network_dhcp 	= networkConfig->inet_static ? NETWORK_DHCP_OFF : NETWORK_DHCP_ON;

	const bool static_active = can_configure && networkConfig->inet_static;
	CMenuForwarder *m1 = new CMenuForwarder(LOCALE_NETWORKMENU_IPADDRESS, static_active, network_address, &networkSettings_NetworkIP);
	CMenuForwarder *m2 = new CMenuForwarder(LOCALE_NETWORKMENU_NETMASK, static_active, network_netmask, &networkSettings_NetMask);
	CMenuForwarder *m3 = new CMenuForwarder(LOCALE_NETWORKMENU_BROADCAST, false,                      network_broadcast);
	broadcast_item = m3;
	CMenuForwarder *m4 = new CMenuForwarder(LOCALE_NETWORKMENU_GATEWAY, static_active, network_gateway, &networkSettings_Gateway);
	CMenuForwarder *m5 = new CMenuForwarder(LOCALE_NETWORKMENU_NAMESERVER, static_active, network_nameserver, &networkSettings_NameServer);
	CMenuForwarder *m8 = new CMenuForwarder(LOCALE_NETWORKMENU_HOSTNAME, can_configure, network_hostname, &networkSettings_Hostname);

	m1->setHint("", LOCALE_MENU_HINT_NET_IPADDRESS);
	m2->setHint("", LOCALE_MENU_HINT_NET_NETMASK);
	m3->setHint("", LOCALE_MENU_HINT_NET_BROADCAST);
	m4->setHint("", LOCALE_MENU_HINT_NET_GATEWAY);
	m5->setHint("", LOCALE_MENU_HINT_NET_NAMESERVER);
	m8->setHint("", LOCALE_MENU_HINT_NET_HOSTNAME);

	dhcpDisable.Add(m1);
	dhcpDisable.Add(m2);
	dhcpDisable.Add(m4);
	dhcpDisable.Add(m5);

	CMenuOptionChooser *o2 = new CMenuOptionChooser(LOCALE_NETWORKMENU_DHCP, &network_dhcp, OPTIONS_OFF0_ON1_OPTIONS, OPTIONS_OFF0_ON1_OPTION_COUNT, can_configure, this);
	o2->setHint("", LOCALE_MENU_HINT_NET_DHCP);

	configEnable.Add(m0);
	if (o1)
		configEnable.Add(o1);
	configEnable.Add(o2);
	configEnable.Add(m8);

	//paint menu items
	networkSettings->addIntroItems(LOCALE_MAINSETTINGS_NETWORK); //intros
	//-------------------------------------------------
	networkSettings->addItem(m0);   //apply

#ifdef ENABLE_NI_WEB
	//web interface submenu
	mf = new CMenuForwarder(LOCALE_NETWORKMENU_HTTPD, true, NULL, &webserver, NULL, CRCInput::RC_green);
	mf->setHint("", LOCALE_MENU_HINT_NET_HTTPD);
	networkSettings->addItem(mf);
#endif

	//ntp submenu
	mf = new CMenuForwarder(LOCALE_NETWORKMENU_NTPTITLE, true, NULL, &ntp, NULL, CRCInput::RC_yellow);
	mf->setHint("", LOCALE_MENU_HINT_NET_NTP);
	networkSettings->addItem(mf);

	showNetworkNTPSetup(&ntp);

#ifdef ENABLE_GUI_MOUNT
	//nfs mount submenu, built when it is entered
	mf = new CMenuForwarder(LOCALE_NETWORKMENU_MOUNT, true, NULL, this, "networkmounts", CRCInput::RC_blue);
	mf->setHint("", LOCALE_MENU_HINT_NET_MOUNT);
	networkSettings->addItem(mf);
#endif

	networkSettings->addItem(GenericMenuSeparatorLine);
	//------------------------------------------------
	if (ifcount)
		addSetting(networkSettings, "ifname", ifcount > 1, this, CRCInput::RC_nokey, false, true);

	if (o1)
		networkSettings->addItem(o1);	//set on start
	networkSettings->addItem(GenericMenuSeparatorLine);
	//------------------------------------------------
	{
		//wireless networks are the business of iwd or wpa_supplicant, reached through their own menu
		wlan_item = new CMenuForwarder(LOCALE_NETWORKMENU_WLAN, false, NULL, this, "wlan");
		wlan_item->setHint("", LOCALE_MENU_HINT_NET_WLAN);
		networkSettings->addItem(wlan_item);
		updateWlan();
		networkSettings->addItem(GenericMenuSeparatorLine);
	}
	//------------------------------------------------
	networkSettings->addItem(mac);	//eth id
	networkSettings->addItem(GenericMenuSeparatorLine);
	//-------------------------------------------------
	networkSettings->addItem(o2);	//dhcp on/off
	networkSettings->addItem(m8);	//hostname
	networkSettings->addItem(GenericMenuSeparatorLine);
	//-------------------------------------------------
	networkSettings->addItem(m1);	//adress
	networkSettings->addItem(m2);	//mask
	networkSettings->addItem(m3);	//broadcast
	networkSettings->addItem(GenericMenuSeparatorLine);
	//------------------------------------------------
	networkSettings->addItem(m4);	//gateway
	networkSettings->addItem(m5);	//nameserver
	networkSettings->addItem(GenericMenuSeparatorLine);
	//------------------------------------------------
	//proxyserver submenu
	mf = new CMenuForwarder(LOCALE_FLASHUPDATE_PROXYSERVER_SEP, true, NULL, &proxy, NULL, CRCInput::RC_0);
	mf->setHint("", LOCALE_MENU_HINT_NET_PROXY);
	networkSettings->addItem(mf);
#ifdef ENABLE_BLUETOOTH
	addBluetoothItem(networkSettings);
#endif

#if 0
	//services
	mf = new CMenuForwarder(LOCALE_NETWORKMENU_SERVICES, true, NULL, &services, NULL, CRCInput::RC_1);
	mf->setHint("", LOCALE_MENU_HINT_NET_SERVICES);
	networkSettings->addItem(mf);
#endif

	//plugins registered with PLUGIN_INTEGRATION_NETWORK
	networkSettings->integratePlugins(PLUGIN_INTEGRATION_NETWORK);

	int ret = 0;
	networkSettings->setFooter(CNetworkSetupFooterButtons, CNetworkSetupFooterButtonCount);
	networkSettings->addKey(NETWORKTEST_KEY, this, "networktest");
	networkSettings->addKey(CRCInput::RC_info, this, "networkshow");
	while (true)
	{
		int res = menu_return::RETURN_EXIT;
		ret = networkSettings->exec(NULL, "");

		if (settingsChanged())
			res = saveChangesDialog();
		if (res == menu_return::RETURN_EXIT)
			break;
	}

	dhcpDisable.Clear();
	configEnable.Clear();
	wlan_item = NULL;
	broadcast_item = NULL;
	delete networkSettings;
	return ret;
}

/* the wireless daemon answers only while it has an interface: applying the
 * settings may start it, and a network may be connected in its own menu */
void CNetworkSetup::updateWlan()
{
	if (!wlan_item)
		return;

	const bool have_wlan = CWlanSetup::available();
	wlan_item->setOption(have_wlan ? CWlanSetup::connectedNetwork(g_settings.ifname) : "");
	wlan_item->setActive(have_wlan);
}

#ifdef ENABLE_BLUETOOTH
void CNetworkSetup::addBluetoothItem(CMenuWidget *menu)
{
	CMenuForwarder *mf = new CMenuForwarder(LOCALE_NETWORKMENU_BLUETOOTH, true, NULL, this, "bluetooth", CRCInput::RC_1);
	mf->setHint("", LOCALE_MENU_HINT_NET_BLUETOOTH);
	menu->addItem(mf);
}
#endif

/*
	The network of a desktop is set up by that desktop. What is left here
	are neutrino's own network services and a look at the active settings.
*/
int CNetworkSetup::showManagedNetworkSetup()
{
	CMenuWidget networkSettings(LOCALE_MAINSETTINGS_HEAD, NEUTRINO_ICON_NETWORK, width, MN_WIDGET_ID_NETWORKSETUP);
	networkSettings.setWizardMode(is_wizard);

	CProxySetup proxy(LOCALE_MAINSETTINGS_NETWORK);

	networkSettings.addIntroItems(LOCALE_MAINSETTINGS_NETWORK);

	CMenuForwarder *mf = NULL;
#ifdef ENABLE_NI_WEB
	//web interface submenu
	CWebserverSetup webserver;
	mf = new CMenuForwarder(LOCALE_NETWORKMENU_HTTPD, true, NULL, &webserver, NULL, CRCInput::RC_green);
	mf->setHint("", LOCALE_MENU_HINT_NET_HTTPD);
	networkSettings.addItem(mf);
#endif

	mf = new CMenuForwarder(LOCALE_FLASHUPDATE_PROXYSERVER_SEP, true, NULL, &proxy, NULL, CRCInput::RC_0);
	mf->setHint("", LOCALE_MENU_HINT_NET_PROXY);
	networkSettings.addItem(mf);
#ifdef ENABLE_BLUETOOTH
	//Bluetooth is the desktop's as well, unless we are told otherwise
	if (getenv("NEUTRINO_BLUETOOTH"))
		addBluetoothItem(&networkSettings);
#endif

	networkSettings.addItem(new CMenuSeparator(CMenuSeparator::LINE | CMenuSeparator::STRING, LOCALE_NETWORKMENU_MANAGED_BY_SYSTEM));
	mf = new CMenuForwarder(LOCALE_NETWORKMENU_SELECT_IF, false, g_settings.ifname);
	networkSettings.addItem(mf);
	mf = new CMenuForwarder(LOCALE_NETWORKMENU_IPADDRESS, false, network_address);
	networkSettings.addItem(mf);

	networkSettings.integratePlugins(PLUGIN_INTEGRATION_NETWORK);

	networkSettings.setFooter(CNetworkSetupFooterButtons, CNetworkSetupFooterButtonCount);
	networkSettings.addKey(NETWORKTEST_KEY, this, "networktest");
	networkSettings.addKey(CRCInput::RC_info, this, "networkshow");

	return networkSettings.exec(NULL, "");
}

int CNetworkSetup::showInterfaceSelectMenu()
{
	int res = menu_return::RETURN_REPAINT;
	std::vector<std::string> ifnames = offeredInterfaces();
	if (ifnames.empty())
	{
		ShowMsg(LOCALE_MESSAGEBOX_ERROR, g_Locale->getText(LOCALE_NETWORKMENU_NO_INTERFACE), CMsgBox::mbrBack, CMsgBox::mbBack);
		return res;
	}

	CMenuWidget menu(LOCALE_MAINSETTINGS_NETWORK, NEUTRINO_ICON_NETWORK, width);
	menu.addIntroItems(LOCALE_NETWORKMENU_SELECT_IF);

	int select = -1;
	CMenuSelectorTarget *selector = new CMenuSelectorTarget(&select);
	for (size_t i = 0; i < ifnames.size(); ++i)
	{
		const std::string status = coreapi::network::interfaceStatus(ifnames[i]);
		char cnt[12];
		sprintf(cnt, "%d", (int)i);

		CMenuForwarder *item = new CMenuForwarder(ifnames[i], true, status.c_str(), selector, cnt);
		item->setItemButton(NEUTRINO_ICON_BUTTON_OKAY, true);
		menu.addItem(item, ifnames[i] == g_settings.ifname);
	}

	res = menu.exec(NULL, "");
	delete selector;

	if (select >= 0 && select < (int)ifnames.size())
	{
		writeRow("ifname", ifnames[select], true);
		changeNotify(LOCALE_NETWORKMENU_SELECT_IF, NULL);
	}

	return res;
}

void CNetworkSetup::showNetworkNTPSetup(CMenuWidget *menu_ntp)
{
	menu_ntp->addIntroItems(LOCALE_NETWORKMENU_NTPTITLE);
	addSetting(menu_ntp, "network_ntpenable");
	addSetting(menu_ntp, "network_ntpserver", true, NULL, CRCInput::RC_nokey, false, false, false,
		   LOCALE_NETWORKMENU_NTPSERVER_HINT1, LOCALE_NETWORKMENU_NTPSERVER_HINT2);
	addSetting(menu_ntp, "network_ntprefresh", true, NULL, CRCInput::RC_nokey, false, false, false,
		   LOCALE_NETWORKMENU_NTPREFRESH_HINT1, LOCALE_NETWORKMENU_NTPREFRESH_HINT2);
}

#ifdef ENABLE_GUI_MOUNT
/*
	Built on entering, not once with the network menu around it. The list of
	active shares below is a snapshot of /proc/mounts, and a snapshot taken
	when the network menu opened would already be stale by the time the user
	arrives here.
*/
int CNetworkSetup::showNetworkNFSMounts(CNETFSMountGui *netfsMountGui)
{
	CMenuWidget menu_nfs(LOCALE_MAINSETTINGS_NETWORK, NEUTRINO_ICON_NETWORK, width, MN_WIDGET_ID_NETWORKSETUP_MOUNTS);
	menu_nfs.addIntroItems(LOCALE_NETWORKMENU_MOUNT);
	CMenuForwarder *mf = new CMenuDForwarder(LOCALE_NFS_MOUNT, true, NULL, new CNFSMountGui(), NULL, CRCInput::RC_red);
	mf->setHint("", LOCALE_MENU_HINT_NET_NFS_MOUNT);
	menu_nfs.addItem(mf);
	mf = new CMenuDForwarder(LOCALE_NFS_UMOUNT, true, NULL, new CNFSUmountGui(), NULL, CRCInput::RC_green);
	mf->setHint("", LOCALE_MENU_HINT_NET_NFS_UMOUNT);
	menu_nfs.addItem(mf);

	showActiveNetworkShares(&menu_nfs);

	menu_nfs.addItem(GenericMenuSeparatorLine);

	const char *used_fstab = netfsMountGui->fstabPath.c_str();
	const char *used_autonet = netfsMountGui->autoPath.c_str();

	CMenuForwarder *fstab = new CMenuForwarder(LOCALE_NETFS_FSTAB_EDIT, true, used_fstab, netfsMountGui, "menu fstab", CRCInput::RC_yellow);
	fstab->setHint(NEUTRINO_ICON_HINT_IMAGELOGO, LOCALE_MENU_HINT_NETFS_MENU_MAIN_FSTAB);
	menu_nfs.addItem(fstab);

	CMenuForwarder *automount = new CMenuForwarder(LOCALE_NETFS_AUTOMOUNT_EDIT, true, used_autonet, netfsMountGui, "menu automount", CRCInput::RC_blue);
	automount->setHint(NEUTRINO_ICON_HINT_IMAGELOGO, LOCALE_MENU_HINT_NETFS_MENU_MAIN_AUTOMOUNT);
	menu_nfs.addItem(automount);

	return menu_nfs.exec(NULL, "");
}
#endif

typedef struct n_isettings_t
{
	int old_network_setting;
	int network_setting;
} n_isettings_struct_t;

//checks settings changes for int settings, returns true on changes
bool CNetworkSetup::checkIntSettings()
{
	n_isettings_t n_isettings[]	=
	{
		{old_network_automatic_start, 	network_automatic_start},
		{old_network_dhcp, 		network_dhcp		}
	};
	for (uint i = 0; i < (sizeof(n_isettings) / sizeof(n_isettings[0])); i++)
		if (n_isettings[i].old_network_setting != n_isettings[i].network_setting)
		{
			dprintf(DEBUG_NORMAL, "[CNetworkSetup]\t[%s - %d],  %d %d -> %d\n", __func__, __LINE__, i, n_isettings[i].old_network_setting, n_isettings[i].network_setting);
			return true;
		}

	return false;
}

typedef struct n_ssettings_t
{
	std::string old_network_setting;
	std::string network_setting;
} n_ssettings_struct_t;

//checks settings changes for int settings, returns true on changes
bool CNetworkSetup::checkStringSettings()
{
	n_ssettings_t n_ssettings[]	=
	{
		{old_network_address,	 	network_address		},
		{old_network_netmask, 		network_netmask		},
		{old_network_broadcast, 	network_broadcast	},
		{old_network_gateway, 		network_gateway		},
		{old_network_nameserver, 	network_nameserver	},
		{old_network_hostname, 		network_hostname	},
		{old_ifname, 			g_settings.ifname	}
	};
	for (uint i = 0; i < (sizeof(n_ssettings) / sizeof(n_ssettings[0])); i++)
		if (n_ssettings[i].old_network_setting != n_ssettings[i].network_setting)
		{
			dprintf(DEBUG_NORMAL, "[CNetworkSetup]\t[%s - %d],  %d: %s -> %s\n", __func__, __LINE__, i, n_ssettings[i].old_network_setting.c_str(), n_ssettings[i].network_setting.c_str());
			return true;
		}
	return false;
}

//returns true, if any settings were changed
bool CNetworkSetup::settingsChanged()
{
	if (!networkConfig->canConfigure())
		return false;

	if (networkConfig->modified_from_orig() || checkStringSettings() || checkIntSettings())
		return true;

	return false;
}

//prepares internal settings before commit
void CNetworkSetup::prepareSettings()
{
	networkConfig->automatic_start 	= (network_automatic_start == 1);
	networkConfig->inet_static 	= (network_dhcp ? false : true);
	networkConfig->address 		= network_address;
	networkConfig->netmask 		= network_netmask;
	networkConfig->broadcast 	= network_broadcast;
	networkConfig->gateway 		= network_gateway;
	networkConfig->nameserver 	= network_nameserver;
	networkConfig->hostname 	= network_hostname;

	readNetworkSettings();
}

typedef struct n_settings_t
{
	neutrino_locale_t addr_name;
	std::string network_settings;
} n_settings_struct_t;

//check for addresses, if dhcp disabled, returns false if any address no definied and shows a message
bool CNetworkSetup::checkForIP()
{
	if (!CNetworkConfig::validHostname(network_hostname))
	{
		ShowMsg(LOCALE_MAINSETTINGS_NETWORK, g_Locale->getText(LOCALE_NETWORKMENU_ERROR_HOSTNAME), CMsgBox::mbrOk, CMsgBox::mbOk, NEUTRINO_ICON_ERROR, width);
		return false;
	}

	n_settings_t n_settings[]	=
	{
		{LOCALE_NETWORKMENU_IPADDRESS, 	network_address		},
		{LOCALE_NETWORKMENU_NETMASK, 	network_netmask		},
		{LOCALE_NETWORKMENU_BROADCAST, 	network_broadcast	},
		{LOCALE_NETWORKMENU_GATEWAY, 	network_gateway		},
		{LOCALE_NETWORKMENU_NAMESERVER, network_nameserver	}
	};

	if (!network_dhcp)
	{
		for (uint i = 0; i < (sizeof(n_settings) / sizeof(n_settings[0])); i++)
		{
			if (n_settings[i].network_settings.empty()) //no definied setting
			{
				dprintf(DEBUG_NORMAL, "\033[33m\[CNetworkSetup]\t[%s - %d], empty address %s\033[0m\n", __func__, __LINE__, g_Locale->getText(n_settings[i].addr_name));
				char msg[64];
				snprintf(msg, 64, g_Locale->getText(LOCALE_NETWORKMENU_ERROR_NO_ADDRESS), g_Locale->getText(n_settings[i].addr_name));
				ShowMsg(LOCALE_MAINSETTINGS_NETWORK, msg, CMsgBox::mbrOk, CMsgBox::mbOk, NEUTRINO_ICON_ERROR, width);
				return false;
			}
		}
	}

	// The backend drops what these refuse without a word, so the user is told here.
	neutrino_locale_t invalid = NONEXISTANT_LOCALE;
	if (!network_dhcp && !CNetworkConfig::validAddress(network_address))
		invalid = LOCALE_NETWORKMENU_IPADDRESS;
	else if (!network_dhcp && !CNetworkConfig::validAddress(network_netmask))
		invalid = LOCALE_NETWORKMENU_NETMASK;
	else if (!network_dhcp && !network_gateway.empty() && !CNetworkConfig::validAddress(network_gateway))
		invalid = LOCALE_NETWORKMENU_GATEWAY;
	else if (!network_nameserver.empty() && !CNetworkConfig::validAddress(network_nameserver))
		invalid = LOCALE_NETWORKMENU_NAMESERVER;
	if (invalid != NONEXISTANT_LOCALE)
	{
		std::string msg = g_Locale->getText(LOCALE_NETWORKMENU_ERROR_INVALID_ENTRY);
		str_replace("%s", g_Locale->getText(invalid), msg);
		ShowMsg(LOCALE_MAINSETTINGS_NETWORK, msg, CMsgBox::mbrOk, CMsgBox::mbOk, NEUTRINO_ICON_ERROR, width);
		return false;
	}

	return true;
}

//saves settings without apply, reboot is required
void CNetworkSetup::saveNetworkSettings()
{
	dprintf(DEBUG_NORMAL, "[CNetworkSetup]\t[%s - %d], saving current network settings...\n", __func__, __LINE__);

	prepareSettings();
	settings_written = networkConfig->commitConfig(true);
	if (settings_written)
		backupNetworkSettings();
}

//saves settings and apply, returns false when the settings were refused and nothing was done
bool CNetworkSetup::applyNetworkSettings()
{
	dprintf(DEBUG_NORMAL, "[CNetworkSetup]\t[%s - %d], apply network settings...\n", __func__, __LINE__);

	if (!networkConfig->canConfigure())
		return false;

	if (!checkForIP())
		return false;

	CHintBox hintBox(LOCALE_MESSAGEBOX_INFO, g_Locale->getText(LOCALE_NETWORKMENU_APPLY_SETTINGS));
	hintBox.paint();

	networkConfig->stopNetwork();
	saveNetworkSettings();
	/* said before the network comes up again, which takes a while with DHCP */
	if (!settings_written)
	{
		hintBox.hide();
		ShowMsg(LOCALE_MAINSETTINGS_NETWORK, LOCALE_NETWORKMENU_ERROR_NOT_WRITTEN, CMsgBox::mbrOk, CMsgBox::mbOk, NEUTRINO_ICON_ERROR, width);
		hintBox.paint();
	}
	networkConfig->startNetwork();

	hintBox.hide();
	return true;
}

//open a message dialog with buttons,
//yes:		applies networksettings and exit network setup
//no:		ask to restore networksettings, and return to menu
int  CNetworkSetup::saveChangesDialog()
{
	// Save the settings after changes, if user wants to!
	int result = 	ShowMsg(LOCALE_MAINSETTINGS_NETWORK, g_Locale->getText(LOCALE_NETWORKMENU_APPLY_SETTINGS_NOW), CMsgBox::mbrYes,
			CMsgBox::mbYes |
			CMsgBox::mbNo,
			NEUTRINO_ICON_QUESTION,
			width);

	switch (result)
	{
		case CMsgBox::mbrYes:
			if (!checkForIP())
				return menu_return::RETURN_REPAINT;
			return exec(NULL, "networkapply");
			break;

		case CMsgBox::mbrNo: //no
			return exec(NULL, "restore");
			break;
	}
	return menu_return::RETURN_REPAINT;
}

//restores settings
void CNetworkSetup::restoreNetworkSettings()
{
	writeRow("ifname", old_ifname, true);
	networkConfig->readConfig(g_settings.ifname);//FIXME ?

	mac_addr			= networkConfig->mac_addr;

	network_automatic_start		= old_network_automatic_start;
	network_dhcp			= old_network_dhcp;
	network_address			= old_network_address;
	network_netmask			= old_network_netmask;
	network_broadcast		= old_network_broadcast;
	updateBroadcast();
	network_nameserver		= old_network_nameserver;
	network_gateway			= old_network_gateway;
	network_hostname		= old_network_hostname;

	networkConfig->automatic_start 	= network_automatic_start;
	networkConfig->inet_static 	= (network_dhcp ? false : true);
	networkConfig->address 		= network_address;
	networkConfig->netmask 		= network_netmask;
	networkConfig->broadcast 	= network_broadcast;
	networkConfig->gateway 		= network_gateway;
	networkConfig->nameserver 	= network_nameserver;
	networkConfig->hostname 	= network_hostname;

	networkConfig->commitConfig();
	changeNotify(LOCALE_NETWORKMENU_SELECT_IF, NULL);
	/* nothing is left to restore, also when an address is another one by now */
	backupNetworkSettings();
}

bool CNetworkSetup::changeNotify(const neutrino_locale_t locale, void * /*Data*/)
{
	if (locale == LOCALE_NETWORKMENU_IPADDRESS || locale == LOCALE_NETWORKMENU_NETMASK)
	{
		/* the editor reports an OK without a change as well */
		if (broadcast_of != network_address + "/" + network_netmask)
			setBroadcast();
	}
	else if (locale == LOCALE_NETWORKMENU_SELECT_IF)
	{
		networkConfig->readConfig(g_settings.ifname);
		readNetworkSettings();
		dprintf(DEBUG_NORMAL, "[CNetworkSetup]\t[%s - %d], using %s, static %d\n", __func__, __LINE__, g_settings.ifname.c_str(), CNetworkConfig::getInstance()->inet_static);

		configEnable.Activate(CNetworkConfig::getInstance()->canConfigure());
		changeNotify(LOCALE_NETWORKMENU_DHCP, &CNetworkConfig::getInstance()->inet_static);
		updateWlan();
	}
	else if (locale == LOCALE_NETWORKMENU_DHCP)
	{
		const bool inet_static = (network_dhcp == NETWORK_DHCP_OFF);
		/* A DHCP server may give out any broadcast address, a static setup
		 * starts with the usual one */
		if (inet_static && !networkConfig->inet_static)
			setBroadcast();
		else if (!inet_static && networkConfig->inet_static)
		{
			network_broadcast = networkConfig->broadcast;
			updateBroadcast();
		}
		CNetworkConfig::getInstance()->inet_static = inet_static;
		dhcpDisable.Activate(CNetworkConfig::getInstance()->inet_static && CNetworkConfig::getInstance()->canConfigure());
	}
	return false;
}

void CNetworkSetup::showCurrentNetworkSettings()
{
	dprintf(DEBUG_NORMAL, "[CNetworkSetup]\t[%s - %d], show current network settings...\n", __func__, __LINE__);
	std::string ip, mask, broadcast, router, nameserver, text;

	netGetIP(g_settings.ifname, ip, mask, broadcast);
	if (ip[0] == 0)
	{
		text = g_Locale->getText(LOCALE_NETWORKMENU_INACTIVE_NETWORK);
	}
	else
	{
		netGetNameserver(nameserver);
		netGetDefaultRoute(router);
#if 0 // i think we can use current networkConfig instance for that
		CNetworkConfig  _networkConfig;
		std::string dhcp = _networkConfig.inet_static ? g_Locale->getText(LOCALE_OPTIONS_OFF) : g_Locale->getText(LOCALE_OPTIONS_ON);
#endif
		std::string dhcp = networkConfig->inet_static ? g_Locale->getText(LOCALE_OPTIONS_OFF) : g_Locale->getText(LOCALE_OPTIONS_ON);

		text = (std::string)g_Locale->getText(LOCALE_NETWORKMENU_DHCP) + ": " + dhcp + '\n'
			+ g_Locale->getText(LOCALE_NETWORKMENU_IPADDRESS) + ": " + ip + '\n'
			+ g_Locale->getText(LOCALE_NETWORKMENU_NETMASK) + ": " + mask + '\n'
			+ g_Locale->getText(LOCALE_NETWORKMENU_BROADCAST) + ": " + broadcast + '\n'
			+ g_Locale->getText(LOCALE_NETWORKMENU_NAMESERVER) + ": " + nameserver + '\n'
			+ g_Locale->getText(LOCALE_NETWORKMENU_GATEWAY) + ": " + router;
	}
#ifdef ENABLE_NI_WEB
	/* The server by its own name and not by the word for what it is. There is
	   one web server on this box now, and somebody reading these two lines to
	   find out where their browser should go is helped by the name they will
	   read everywhere else about it.

	   What is shown is what the server is running on and not what its file
	   says, which is the same thing on every start and is the interesting
	   difference on a box where a save could not be applied. */
	const httpd::WebSettings web = httpd::currentWebSettings();

	text += '\n';
	text += "ni-web ";
	text += g_Locale->getText(LOCALE_NETWORKMENU_HTTPD_PORT);
	text += ": ";
	text += to_string(web.port);
	text += '\n';
	text += "ni-web ";
	text += g_Locale->getText(LOCALE_NETWORKMENU_HTTPD_HOST);
	text += ": ";
	text += web.bind_address;
#endif
	text += "\n\n" + getTimeSyncSettingsText("", false);
	ShowMsg(LOCALE_NETWORKMENU_SHOW, text, CMsgBox::mbrBack, CMsgBox::mbBack); // UTF-8
}

const char *CNetworkSetup::mypinghost(std::string &host)
{
	int retvalue = pinghost(host);
	switch (retvalue)
	{
		case 1: return (g_Locale->getText(LOCALE_PING_OK));
		case 0: return (g_Locale->getText(LOCALE_PING_UNREACHABLE));
		case -1: return (g_Locale->getText(LOCALE_PING_PROTOCOL));
		case -2: return (g_Locale->getText(LOCALE_PING_SOCKET));
	}
	return "";
}

std::string CNetworkSetup::getTimeSyncSettingsText(const std::string &offset,
						   const bool test_server)
{
	const neutrino_locale_t mode = g_settings.network_ntpenable ?
		LOCALE_OPTIONS_NTP_ON : LOCALE_OPTIONS_NTP_OFF;
	const std::string server = g_settings.network_ntpserver.empty() ?
		"-" : g_settings.network_ntpserver;
	std::string text = std::string(g_Locale->getText(LOCALE_NETWORKMENU_NTPTITLE)) +
		":\n";

	text += offset + g_Locale->getText(LOCALE_NETWORKMENU_NTPENABLE) + ": " +
		g_Locale->getText(mode) + "\n";
	text += offset + g_Locale->getText(LOCALE_NETWORKMENU_NTPSERVER) + ": " + server;
	if (test_server && g_settings.network_ntpenable && !g_settings.network_ntpserver.empty()) {
		std::string ping_server = g_settings.network_ntpserver;
		text += " " + std::string(mypinghost(ping_server));
	}
	text += "\n";
	text += offset + g_Locale->getText(LOCALE_NETWORKMENU_NTPREFRESH) + ": " + g_settings.network_ntprefresh;

	return text;
}

void CNetworkSetup::testNetworkSettings()
{
	dprintf(DEBUG_NORMAL, "[CNetworkSetup]\t[%s - %d], doing network test...\n", __func__, __LINE__);

	std::string our_ip, our_mask, our_broadcast, our_gateway, our_nameserver;

	std::string text, offset = "    ";

	//set test-url and test-ip
	std::string test_url = "www.neutrino-images.de";
	std::string test_ip = "178.32.218.87";

	//set homepage-default
	std::string homepage_default = "www.google.de";

	//get homepage from image metadata, fallback to legacy /.version
	std::string homepage = "";
	CConfigFile config('\t');
	if (!config.loadConfig(IMAGE_METADATA_FILE))
		config.loadConfig(IMAGE_VERSION_FILE);
	homepage = config.getString("homepage", homepage_default);

	//use default homepage if homepage missing
	if (homepage.length() == 0)
		homepage = homepage_default;

	if (networkConfig->inet_static)
	{
		our_ip = networkConfig->address;
		our_mask = networkConfig->netmask;
		our_broadcast = networkConfig->broadcast;
		our_gateway = networkConfig->gateway;
		our_nameserver = networkConfig->nameserver;
	}
	else
	{
		// FIXME test with current, not changed ifname ?
		netGetIP(old_ifname, our_ip, our_mask, our_broadcast);
		netGetDefaultRoute(our_gateway);
		netGetNameserver(our_nameserver);
	}

	printf("testNw IP: %s\n", our_ip.c_str());
	printf("testNw MAC-address: %s\n", old_mac_addr.c_str());
	printf("testNw Netmask: %s\n", our_mask.c_str());
	printf("testNw Broadcast: %s\n", our_broadcast.c_str());
	printf("testNw Gateway: %s\n", our_gateway.c_str());
	printf("testNw Nameserver: %s\n", our_nameserver.c_str());
	printf("testNw Homepage: %s\n", homepage.c_str());

	if (our_ip.empty())
	{
		text = g_Locale->getText(LOCALE_NETWORKMENU_INACTIVE_NETWORK);
		text += "\n\n" + getTimeSyncSettingsText(offset, true);
	}
	else
	{
		//Box
		text = "Box (" + old_mac_addr + "):\n";
		text += offset + our_ip + " " + mypinghost(our_ip) + "\n";

		//Gateway
		text += (std::string)g_Locale->getText(LOCALE_NETWORKMENU_GATEWAY) + " (Router):\n";
		text += offset + our_gateway + " " + mypinghost(our_gateway) + "\n";

		//Nameserver
		text += (std::string)g_Locale->getText(LOCALE_NETWORKMENU_NAMESERVER) + ":\n";
		text += offset + our_nameserver + " " + mypinghost(our_nameserver) + "\n";

		//Time sync
		text += "\n" + getTimeSyncSettingsText(offset, true) + "\n";

		//test-url
		text += "\n" + test_url + ":\n";
		text += offset + "via IP (" + test_ip + "): " + mypinghost(test_ip) + "\n";
		if (pinghost(our_nameserver) == 1)
		{
			text += offset + "via DNS: " + mypinghost(test_url) + "\n";
		}

		//homepage from /.version (or homepage-default)
		if (homepage.compare(test_url) != 0)
		{
			if (pinghost(our_nameserver) == 1)
			{
				text += homepage + ":\n";
				text += offset + "via DNS: " + mypinghost(homepage) + "\n";
			}
		}
	}

	ShowMsg(LOCALE_NETWORKMENU_TEST, text, CMsgBox::mbrBack, CMsgBox::mbBack, NEUTRINO_ICON_NETWORK, MSGBOX_MIN_WIDTH, NO_TIMEOUT, false, CMsgBox::AUTO_WIDTH | CMsgBox::AUTO_HIGH);
}

