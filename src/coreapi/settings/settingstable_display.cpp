/*
 * settingstable_display.cpp - front display settings, one row per field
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

#include "settingstable.h"
#include "settingsfield.h"
#include "predicates.h"
#include "boxdefaults.h"
#include "couple.h"
#include "choicesources.h"
#include "coreapi/base/deps.h"

namespace coreapi
{

namespace
{

/* Everything the box shows on a display of its own: the front panel, the
   graphical LCD and the LCD4Linux panel.

   Two thirds of these sit behind a build condition, because that is where the
   settings struct puts the fields for the graphical LCD and for LCD4Linux
   behind them. Neither condition is one check-hardware.sh reads,
   so the rows behind them are compiled by nothing that runs here. */

/* The boxes whose front panel shows digits only, the ones whose libstb-hal
   names HW_DISPLAY_LED_NUM. They are named in a #define rather than in the #if
   below: check-hardware.sh compiles a table in every combination of the
   conditions its #if lines name, and six boxes that exclude each other would
   make that 512 builds where one name makes it 8. Each box is still compiled
   on its own, as every condition the table mentions is. */
#define LCD_SHOWS_DIGITS (BOXMODEL_H7 || BOXMODEL_BRE2ZE4K || BOXMODEL_HD60 \
		|| BOXMODEL_HD61 || BOXMODEL_OSMINI4K || BOXMODEL_OSMIO4K)

constexpr EnumValue kLcdInfoLine[] =
{
#if LCD_SHOWS_DIGITS
	option(0).label("lcd_info_line_channelnumber"),
#else
	option(0).label("lcd_info_line_channelname"),
#endif
	option(1).label("lcd_info_line_clock")
};

constexpr EnumValue kOffAtZero[] =
{
	option(0).label("options.off")
};

constexpr EnumValue kOffAtMinusOne[] =
{
	option(-1).label("options.off")
};

/* A panel whose driver takes no count reads the number only as a flag, so
   there the setting is an off and an on, nought and one, under a label of
   its own. */
constexpr Shape kLcdScrollFlag = shape(ValueType::Bool, "lcdmenu.scroll")
	.range(0, 1)
	.offered(vfdEnabled);

constexpr EnumValue kLedMode[] =
{
	option(0).label("ledcontroler.off"),
	option(1).label("ledcontroler.on.all"),
	option(2).label("ledcontroler.on.led1"),
	option(3).label("ledcontroler.on.led2")
};

constexpr EnumValue kLcd4lSupport[] =
{
	option(0).label("lcd4l_support_off"),
	option(1).label("lcd4l_support_auto"),
	option(2).label("lcd4l_support_on")
};

/* The four panels the box can drive, named by their sizes and not by words a
   locale would carry. The numbers are those of the driver's panel enum. */
constexpr EnumValue kLcd4lDisplayType[] =
{
	option(0).text("320x240 Pearl DPF"),
	option(1).text("800x480 Samsung SPF"),
	option(2).text("800x600 Samsung SPF"),
	option(3).text("1024x600 Samsung SPF")
};

#ifdef ENABLE_LCD4LINUX
// Only the 320x240 panel has the skins 1 to 3.
constexpr Condition kPearlPanel[] =
{
	when("lcd4l_display_type").is(0)
};

constexpr EnumValue kLcd4lSkin[] =
{
	option(0).label("lcd4l_skin_0"),
	option(1).label("lcd4l_skin_1").offeredWhen(kPearlPanel),
	option(2).label("lcd4l_skin_2").offeredWhen(kPearlPanel),
	option(3).label("lcd4l_skin_3").offeredWhen(kPearlPanel),
	option(4).label("lcd4l_skin_4"),
	option(100).label("lcd4l_skin_100")
};
#endif

#ifdef ENABLE_LCD4LINUX
/* The panel's ceiling, read as a write is checked, so the screen and every write path stop at
   the same number. A write that names the panel too is judged on that one. Ten is the wider
   panel's, which the row's constants keep as the outer limit. */
long lcd4lBrightnessMax(const ValueLookup *now)
{
	long type = 0;
	const bool read = now != NULL ? now->read("lcd4l_display_type", &type, now->context)
	                              : settingsSource().readInt("lcd4l_display_type", type) == Status::Ok;
	if (!read)
		return 10;
	return settings::lcd4lBrightnessCeiling(type);
}

/* The panel's floor, read the same way: zero for the Samsung panels and one for the Pearl
   one. Where the panel cannot be read the floor stays one, as it was for every panel. */
long lcd4lBrightnessMin(const ValueLookup *now)
{
	long type = 0;
	const bool read = now != NULL ? now->read("lcd4l_display_type", &type, now->context)
	                              : settingsSource().readInt("lcd4l_display_type", type) == Status::Ok;
	if (!read)
		return 1;
	return settings::lcd4lBrightnessFloor(type);
}
#endif

#if defined(ENABLE_GRAPHLCD) || defined(ENABLE_LCD4LINUX)
/* Both standby brightnesses are offered only where the box really goes to
   standby. The flag is inverted and reads nought as on, which is why the
   comparison is against nought and not against one. */
constexpr Condition kNotRealShutdown[] =
{
	when("shutdown_real").is(0)
};
#endif

#ifdef ENABLE_GRAPHLCD
// The bar's colour matters only while the bar is drawn.
constexpr Condition kGlcdProgressbarColorOn[] =
{
	when("glcd_progressbar").isNot(0)
};

long glcdEnableDefault()
{
	return hasGraphicPanel() ? 1 : 0;
}

long glcdScrollSpeedDefault()
{
	if (boxdefault::kScrollSpeedOne)
		return 1;
	if (boxdefault::kScrollSpeedTwo)
		return 2;
	return 5;
}
#endif

constexpr Descriptor kSettings[] =
{
	/* The channel line the front panel shows. A display of digits words
	   nought as the channel number (the H7, the BRE2ZE4K, the HD60, the HD61,
	   the OS mini 4K and the OS mio 4K, whose libstb-hal names
	   HW_DISPLAY_LED_NUM), every other box as the channel name. */
	enumRow("lcd_info_line")
		.section("display")
		.label("lcd_info_line")
		.hint("menu.hint_vfd_infoline")
		.defaultValue(0)
		.values(kLcdInfoLine)
		.field(COREAPI_NUMBER_FIELD_ON(lcd_info_line, vfdEnabled, NULL)),
	boolRow("lcd_notify_rclock")
		.section("display")
		.label("lcdmenu.notify_rclock")
		.hint("menu.hint_vfd_notify_rclock")
		.defaultValue(1)
		.field(COREAPI_NUMBER_FIELD_ON(lcd_notify_rclock, vfdEnabled, NULL)),
	/* How many times a line too long for the panel is scrolled past, under the
	   label "scroll repeats". Where the driver takes no count the second shape
	   applies: an off and an on under the plain scroll label, which hold the
	   same number to nought and one. Where the panel is not wired up the row
	   is in neither shape, like its neighbours, while the shape stays what
	   the driver takes. */
	intRow("lcd_scroll")
		.section("display")
		.label("lcdmenu.scroll_repeats")
		.hint("menu.hint_vfd_scroll")
		.range(0, 999)
		.defaultValue(1)
		.values(kOffAtZero)
		.field(COREAPI_NUMBER_FIELD_ON(lcd_scroll, vfdCountsScrolls, &kLcdScrollFlag)),
	/* The floor is what off means rather than nought, which is a brightness of
	   none. The ceiling is the panel's and the build decides it. */
	intRow("lcd_dim_brightness")
		.section("display")
		.group(&kDisplayBrightness)
		.label("lcdmenu.dim_brightness")
		.hint("menu.hint_vfd_brightnessdim")
#ifdef ENABLE_LCD
		.range(-1, 255)
#else
		.range(-1, 15)
#endif
		.defaultValue(0)
		.values(kOffAtMinusOne)
		.field(COREAPI_NUMBER_FIELD_ON(lcd_setting_dim_brightness, canSetPanelBrightness, NULL)),
	/* Minutes kept as text of at most three digits, read with atoi. A String
	   row carries neither the length nor the digits. */
	textRow("lcd_dim_time")
		.section("display")
		.group(&kDisplayBrightness)
		.label("lcdmenu.dim_time")
		.hint("menu.hint_vfd_dimtime")
		.defaultValue("0")
		.text(kRuleNumberText3)
		.field(COREAPI_TEXT_FIELD_ON(lcd_setting_dim_time, canSetPanelBrightness, NULL)),
	enumRow("led_tv_mode")
		.section("display")
		.group(&kDisplayLeds)
		.label("ledcontroler.mode.tv")
		.hint("menu.hint_leds_tv")
		.defaultValue(2)
		.values(kLedMode)
		.field(COREAPI_NUMBER_FIELD_ON(led_tv_mode, hasLedMenu, NULL)),
	enumRow("led_standby_mode")
		.section("display")
		.group(&kDisplayLeds)
		.label("ledcontroler.mode.standby")
		.hint("menu.hint_leds_standby")
		.defaultValue(3)
		.values(kLedMode)
		.field(COREAPI_NUMBER_FIELD_ON(led_standby_mode, hasLedMenu, NULL)),
	enumRow("led_deep_mode")
		.section("display")
		.group(&kDisplayLeds)
		.label("ledcontroler.mode.deepstandby")
		.hint("menu.hint_leds_deepstandby")
		.defaultValue(3)
		.values(kLedMode)
		.field(COREAPI_NUMBER_FIELD_ON(led_deep_mode, hasLedMenu, NULL)),
	enumRow("led_rec_mode")
		.section("display")
		.group(&kDisplayLeds)
		.label("ledcontroler.mode.record")
		.hint("menu.hint_leds_record")
		.defaultValue(1)
		.values(kLedMode)
		.field(COREAPI_NUMBER_FIELD_ON(led_rec_mode, hasLedMenu, NULL)),
	boolRow("led_blink")
		.section("display")
		.group(&kDisplayLeds)
		.label("ledcontroler.blink")
		.hint("menu.hint_leds_blink")
		.defaultValue(1)
		.field(COREAPI_NUMBER_FIELD_ON(led_blink, hasLedMenu, NULL)),
	boolRow("backlight_tv")
		.section("display")
		.group(&kDisplayBacklight)
		.label("ledcontroler.backlight.tv")
		.hint("menu.hint_leds_tv")
		.defaultValue(1)
		.field(COREAPI_NUMBER_FIELD_ON(backlight_tv, hasBacklight, NULL)),
	boolRow("backlight_standby")
		.section("display")
		.group(&kDisplayBacklight)
		.label("ledcontroler.backlight_standby")
		.menuLabel("ledcontroler.mode.standby")
		.hint("menu.hint_leds_standby")
		.defaultValue(0)
		.field(COREAPI_NUMBER_FIELD_ON(backlight_standby, hasBacklight, NULL)),
	boolRow("backlight_deepstandby")
		.section("display")
		.group(&kDisplayBacklight)
		.label("ledcontroler.backlight_deepstandby")
		.menuLabel("ledcontroler.mode.deepstandby")
		.hint("menu.hint_leds_deepstandby")
		.defaultValue(0)
		.field(COREAPI_NUMBER_FIELD_ON(backlight_deepstandby, hasBacklight, NULL)),
#ifdef ENABLE_GRAPHLCD
	/* The default is the box's own display: the loader asks the hardware whether
	   the panel is a graphical one. Nought is what a box without one gets. */
	boolRow("glcd_enable")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.enable")
		.defaultValue(0)
		.defaultFrom(glcdEnableDefault)
		.field(COREAPI_NUMBER_FIELD(glcd_enable)),
	/* An index into the driver list of the display's configuration file. The box turns
	   one outside it into nought, which is why a wide ceiling is safe. */
	intRow("glcd_selected_config")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.display")
		.range(0, 99)
		.defaultValue(0)
		.choicesFrom(glcdConfigs)
		.field(COREAPI_NUMBER_FIELD(glcd_selected_config)),
	textRow("glcd_logodir")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.logodir")
		.defaultValue(TARGET_ROOT "/media/sda1/logos")
		.text(kRuleDirectory)
		.field(COREAPI_TEXT_FIELD(glcd_logodir)),
	intRow("glcd_brightness")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.brightness")
		.range(0, 10)
		.defaultValue(GLCD_DEFAULT_BRIGHTNESS)
		.field(COREAPI_NUMBER_FIELD(glcd_brightness)),
	intRow("glcd_brightness_standby")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.brightness_standby")
		.range(0, 10)
		.defaultValue(GLCD_DEFAULT_BRIGHTNESS_STANDBY)
		.changeableWhen(kNotRealShutdown)
		.field(COREAPI_NUMBER_FIELD(glcd_brightness_standby)),
	intRow("glcd_brightness_dim")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.brightness_dim")
		.range(0, 10)
		.defaultValue(GLCD_DEFAULT_BRIGHTNESS_DIM)
		.field(COREAPI_NUMBER_FIELD(glcd_brightness_dim)),
	/* Seconds kept as text, five digits and no more. A String row carries
	   neither. */
	textRow("glcd_brightness_dim_time")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.brightness_dim_time")
		.defaultValue(GLCD_DEFAULT_BRIGHTNESS_DIM_TIME)
		.text(kRuleNumberText5)
		.field(COREAPI_TEXT_FIELD(glcd_brightness_dim_time)),
	boolRow("glcd_scroll")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.scroll")
		.defaultValue(1)
		.field(COREAPI_NUMBER_FIELD(glcd_scroll)),
	/* The default is the box model's: the VU Uno 4K SE gets one and four more
	   VU boxes get two, which default_fn states. Five is what every other box
	   gets. */
	intRow("glcd_scroll_speed")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.scroll_speed")
		.range(1, 63)
		.defaultValue(5)
		.defaultFrom(glcdScrollSpeedDefault)
		.field(COREAPI_NUMBER_FIELD(glcd_scroll_speed)),
	boolRow("glcd_mirror_osd")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.mirror_osd")
		.defaultValue(0)
		.field(COREAPI_NUMBER_FIELD(glcd_mirror_osd)),
	boolRow("glcd_mirror_video")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.mirror_video")
		.defaultValue(0)
		.field(COREAPI_NUMBER_FIELD(glcd_mirror_video)),
#endif
#ifdef ENABLE_LCD4LINUX
	enumRow("lcd4l_support")
		.section("display")
		.group(&kDisplayLcd4l)
		.label("lcd4l_support")
		.hint("menu.hint_lcd4l_support")
		.defaultValue(0)
		.values(kLcd4lSupport)
		.field(COREAPI_NUMBER_FIELD(lcd4l_support)),
	textRow("lcd4l_logodir")
		.section("display")
		.group(&kDisplayLcd4l)
		.label("lcd4l_logodir")
		.hint("menu.hint_lcd4l_logodir")
		.defaultValue(TARGET_ROOT "/media/sda1/logos")
		.text(kRuleDirectory)
		.field(COREAPI_TEXT_FIELD(lcd4l_logodir)),
	enumRow("lcd4l_display_type")
		.section("display")
		.group(&kDisplayLcd4l)
		.label("lcd4l_display_type")
		.hint("menu.hint_lcd4l_display_type")
		.defaultValue(0)
		.values(kLcd4lDisplayType)
		.field(COREAPI_NUMBER_FIELD(lcd4l_display_type)),
	enumRow("lcd4l_skin")
		.section("display")
		.group(&kDisplayLcd4l)
		.label("lcd4l_skin")
		.hint("menu.hint_lcd4l_skin")
		.defaultValue(0)
		.values(kLcd4lSkin)
		.field(COREAPI_NUMBER_FIELD(lcd4l_skin)),
	boolRow("lcd4l_skin_radio")
		.section("display")
		.group(&kDisplayLcd4l)
		.label("lcd4l_skin_radio")
		.hint("menu.hint_lcd4l_skin_radio")
		.defaultValue(0)
		.field(COREAPI_NUMBER_FIELD(lcd4l_skin_radio)),
	/* The bounds are the panel's and the box asks them at run time: one to seven
	   for the Pearl panel and zero to ten for the three Samsung ones. Zero to ten
	   is the wider and holds every value either offers. */
	intRow("lcd4l_brightness")
		.section("display")
		.group(&kDisplayLcd4l)
		.label("lcd4l_brightness")
		.hint("menu.hint_lcd4l_brightness")
		.range(0, 10)
		.minNow(lcd4lBrightnessMin)
		.maxNow(lcd4lBrightnessMax)
		.defaultValue(7)
		.field(COREAPI_NUMBER_FIELD(lcd4l_brightness)),
	intRow("lcd4l_brightness_standby")
		.section("display")
		.group(&kDisplayLcd4l)
		.label("lcd4l_brightness_standby")
		.hint("menu.hint_lcd4l_brightness_standby")
		.range(0, 10)
		.minNow(lcd4lBrightnessMin)
		.maxNow(lcd4lBrightnessMax)
		.defaultValue(3)
		.changeableWhen(kNotRealShutdown)
		.field(COREAPI_NUMBER_FIELD(lcd4l_brightness_standby)),
	boolRow("lcd4l_convert")
		.section("display")
		.group(&kDisplayLcd4l)
		.label("lcd4l_convert")
		.hint("menu.hint_lcd4l_convert")
		.defaultValue(1)
		.field(COREAPI_NUMBER_FIELD(lcd4l_convert)),
	/* Read by the web interface out of the saved file and by nothing in the
	   program, so a written value takes effect when it has been saved and not
	   before. */
	boolRow("lcd4l_screenshots")
		.section("display")
		.group(&kDisplayLcd4l)
		.label("lcd4l_screenshots")
		.hint("menu.hint_lcd4l_screenshots")
		.defaultValue(0)
		.field(COREAPI_NUMBER_FIELD(lcd4l_screenshots)),
#endif

#ifdef ENABLE_GRAPHLCD
	/* The name of the panel theme, picked from a file list and read at start.
	   Its default is a migration name where the box has no settings file yet
	   and empty otherwise, which is what every box that has saved once gets. */
	textRow("glcd_theme_name")
		.section("display")
		.group(&kDisplayGlcd)
		.defaultValue("")
		.needsRestart()
		.text(kRuleNameFromList)
		.field(COREAPI_TEXT_FIELD(glcd_theme_name)),
	/* The panel theme's colours, steps from 0 to 100 as the theme colours are. The panel has
	   no alpha. The defaults are the ones its theme file falls back to. */
	colorRow("glcd_theme.glcd_foreground_color")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.color_fg")
		.defaultValue("#ffffff")
		.field(COREAPI_COLOR_FIELD(glcd_theme, glcd_foreground_color, false)),
	colorRow("glcd_theme.glcd_background_color")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.color_bg")
		.defaultValue("#000000")
		.field(COREAPI_COLOR_FIELD(glcd_theme, glcd_background_color, false)),
	colorRow("glcd_theme.glcd_progressbar_color")
		.section("display")
		.group(&kDisplayGlcd)
		.label("glcd.progressbar_color")
		.defaultValue("#fafafa")
		.changeableWhen(kGlcdProgressbarColorOn)
		.field(COREAPI_COLOR_FIELD(glcd_theme, glcd_progressbar_color, false)),
#endif
};

} // anonymous namespace

const Descriptor *settingsTableDisplay(size_t &count)
{
	count = sizeof(kSettings) / sizeof(kSettings[0]);
	return kSettings;
}

} // namespace coreapi
