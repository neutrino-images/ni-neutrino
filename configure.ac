# explicit defines for calendar version
define(ver_major, 2027)
define(ver_minor, 01)
# ver_micro counts commits since last tag. Set tag with 'git tag NI-YYYY.MM <commit>'
define(ver_micro, m4_esyscmd([
	GITTAG=$(git tag -l "NI-*" --sort=version:refname | tail -n1);
	GITREV=$(git rev-list $GITTAG..HEAD --count);
	printf "$GITREV"
]))

# sync with current git
define(ver_git, m4_esyscmd([
	GITBRANCH=$(git rev-parse --abbrev-ref HEAD);
	GITDESCRIBE=$(git describe --always --tags --dirty);
	printf "$GITDESCRIBE $GITBRANCH"
]))

define(ver_date, m4_esyscmd([
	BUILTDATE=$(date);
	printf "$BUILTDATE"
]))

AC_INIT([NI-Neutrino],[ver_major.ver_minor.ver_micro],[https://www.neutrino-images.de],[],[https://github.com/neutrino-images/ni-neutrino])
AM_INIT_AUTOMAKE([nostdinc foreign])
m4_ifdef([AM_SILENT_RULES], [AM_SILENT_RULES])

AC_DEFINE(PACKAGE_VERSION_MAJOR, ver_major, [Major version number])
# handle PACKAGE_VERSION_MINOR as string because of possible leading zero
AC_DEFINE(PACKAGE_VERSION_MINOR, "ver_minor", [Minor version number])
AC_DEFINE(PACKAGE_VERSION_MICRO, ver_micro, [Micro version number])
AC_DEFINE(PACKAGE_VERSION_GIT, "ver_git", [internal vcs version info])
AC_DEFINE(PACKAGE_VERSION_DATE, "ver_date", [internal built date])

TUXBOX_APPS
TUXBOX_APPS_DIRECTORY
TUXBOX_APPS_PKGCONFIG
TUXBOX_BOXTYPE

AC_PROG_CC
AC_PROG_CXX
AC_DISABLE_STATIC
LT_INIT

dnl Keep off_t consistent across all translation units, independent of local
dnl include order and LTO unit merging.
AS_CASE([" $CPPFLAGS "],
	[*" -D_FILE_OFFSET_BITS=64 "*], [],
	[CPPFLAGS="$CPPFLAGS -D_FILE_OFFSET_BITS=64"])

# Set default for ARFLAGS, since autoconf does not have a macro for it.
# This allows people to set it when running configure or make
test -n "$ARFLAGS" || ARFLAGS="cr"
AC_SUBST(ARFLAGS)

# Add build information to local_build_config.h.tmp
# -------------------------------------------------
rm -f local_build_config.h.tmp
cat > local_build_config.h.tmp << EOF
/* Build system under which the program was compiled on. */
#define USED_BUILD "$build"
/* Define to the used CXXFLAGS to compile this package. */
#define USED_CXXFLAGS "$CXXFLAGS"
EOF
if COMPILER=`$CC --version | head -n 1`; then
	cat >> local_build_config.h.tmp <<-EOF
	/* Define to name and version of used compiler */
	#define USED_COMPILER "$COMPILER"
	EOF
fi
# only update header if it differs to avoid unnecessary rebuilds
if ! diff local_build_config.h.tmp local_build_config.h >/dev/null 2>&1; then
	rm -f local_build_config.h
	mv local_build_config.h.tmp local_build_config.h
else
	rm -f local_build_config.h.tmp
fi

AC_ARG_ENABLE(ffmpegdec,
	AS_HELP_STRING([--enable-ffmpegdec], [enable ffmpeg decoder support @<:@default=no@:>@]))
if test "$enable_ffmpegdec" = "yes"; then
	AC_DEFINE(ENABLE_FFMPEGDEC, 1, [include ffmpeg decoder support])
fi
AM_CONDITIONAL(ENABLE_FFMPEGDEC, test "$enable_ffmpegdec" = "yes")

if test "$enable_ffmpegdec" != "yes"; then

AC_ARG_WITH(tremor,
	AS_HELP_STRING([--with-tremor], [use libvorbisidec instead of libogg/libvorbis @<:@default=no@:>@]),
	[TREMOR="$withval"],
	[TREMOR=no])

AC_ARG_WITH(tremor-static,
	AS_HELP_STRING([--with-tremor-static], [use statically linked libvorbisidec instead of libogg/libvorbis @<:@default=no@:>@]),
	[TREMOR_STATIC="$withval"],
	[TREMOR_STATIC=no])

if test "$TREMOR_STATIC" = "yes"; then
	TREMOR=yes
fi

if test "$TREMOR" = "yes"; then
	TUXBOX_APPS_LIB_PKGCONFIG(VORBISIDEC,vorbisidec)
	AC_DEFINE(USE_TREMOR, 1, use libvorbisidec/tremor library)
fi

if test "$TREMOR_STATIC" = "yes"; then
	# hack to get the static lib location from the pkg-config data
	VORBISIDEC_LIBS="$(echo $VORBISIDEC_LIBS | sed 's@-L@@; s@ -l.*@/libvorbisidec.a@;')"
fi

TUXBOX_APPS_LIB_PKGCONFIG_CHECK(ID3TAG,libid3tag)
if test x"$ID3TAG_EXISTS" != xyes; then
	TUXBOX_APPS_LIB_PKGCONFIG(ID3TAG,id3tag)
fi

TUXBOX_APPS_LIB_PKGCONFIG_CHECK(MAD,libmad)
if test x"$MAD_EXISTS" != xyes; then
	TUXBOX_APPS_LIB_PKGCONFIG(MAD,mad)
fi

TUXBOX_APPS_LIB_PKGCONFIG_CHECK(OGG,ogg)
if test -z "$OGG_CFLAGS" ; then
	TUXBOX_APPS_LIB_PKGCONFIG(OGG,ogg)
fi

fi # test "$enable_ffmpegdec"

TUXBOX_APPS_LIB_PKGCONFIG(SWRESAMPLE,libswresample)

AM_CONDITIONAL(USE_TREMOR, test "$TREMOR" = "yes")

# TUXBOX_APPS_LIB_PKGCONFIG(OPENSSL,openssl)
TUXBOX_APPS_LIB_PKGCONFIG(CURL,libcurl)

# Unlike the 0.9.71 this replaces, which was an API floor and stood for the
# release where the access handler's return type became enum MHD_Result, this
# number says nothing about the API. Every call this server makes is unchanged
# since 0.9.71 and it would still compile and run against it.
#
# It is a refusal to build against a library with holes we know about. 1.0.4
# and 1.0.5 fixed HTTP request smuggling (CWE-444), which on this box is the
# way past the only check that decides what a caller may do, and 1.0.3 fixed
# ready connections being skipped, possibly forever, while another was
# suspended, which is the shape every event stream and every live stream here
# puts the daemon in.
#
# A version floor is normally the wrong instrument for this, because a
# distribution backports a fix without moving the number and such a floor then
# rejects a library that is perfectly sound. That objection does not apply
# here: the buildsystem fetches and builds this from source for the box, and
# the container these pages are developed in does the same, so nothing that
# meets this check is ever a distribution's build with a distribution's
# patches. Should that change, this number is the first thing that has to.
PKG_CHECK_MODULES([MHD], [libmicrohttpd >= 1.0.10], [], [
	AC_MSG_ERROR([libmicrohttpd >= 1.0.10 not found])
])

# The words the API document carries about itself: the summary of each route,
# what each parameter says about itself and what each member of an answer says
# about itself. Off leaves every path, parameter and shape exactly where they
# are and takes out only those, because what reads that document is the type
# generation for the pages and the cases that hold this server to it, and both
# of those read the structure. On by default, a box being no use to whoever is
# writing against it without them.
AC_ARG_ENABLE(api-doc,
	AS_HELP_STRING([--disable-api-doc], [leave the descriptions out of the API document @<:@default=yes@:>@]),
	[enable_api_doc="$enableval"],
	[enable_api_doc="yes"])

if test "$enable_api_doc" != "yes"; then
	AC_DEFINE(DISABLE_API_DOC, 1, [leave the descriptions out of the API document])
fi
# The page that reads that document goes with it. Off used to take the prose
# out of the document and install the reader for it anyway, which is four
# hundred kilobytes of flash for a page whose whole purpose is to show what was
# just left out. On a box with twenty eight megabytes that is the difference
# between fitting and not.
AM_CONDITIONAL(ENABLE_API_DOC, test "$enable_api_doc" = "yes")

# On, the JavaScript and CSS of the web pages go onto the box minified; the
# tree keeps its prose and its layout. Done on the build host by esbuild
# (data/ni-web/minify.sh), which has to be found there; ni-buildsystem builds
# it as host-esbuild. Saves about 280 KB of flash, worth it on a box with
# little.
# Off by default: the pages are installed as they are in the tree, which is
# easier to read on a box while debugging.
AC_ARG_ENABLE(web-strip,
	AS_HELP_STRING([--enable-web-strip], [install the web pages minified @<:@default=no@:>@]),
	[enable_web_strip="$enableval"],
	[enable_web_strip="no"])
AC_ARG_VAR([ESBUILD], [esbuild on the build host, to minify the web pages])
if test "$enable_web_strip" = "yes"; then
	AC_PATH_PROGS([ESBUILD], [esbuild])
	test -n "$ESBUILD" || AC_MSG_ERROR([esbuild is needed to minify the web pages; install it, set ESBUILD or configure without --enable-web-strip])
	WEB_STRIP='$(SHELL) $(abs_top_srcdir)/data/ni-web/minify.sh $(ESBUILD)'
else
	WEB_STRIP=cp
fi
AC_SUBST(WEB_STRIP)

# The copied control API, the seventy-four handlers under /control/ that the
# old web server used to answer alone (see src/httpd/compat/). A size lever
# for a box like nevis, which nothing still calling that surface runs on: off
# takes the whole layer out rather than leaving it linked and unreachable,
# because a handler nothing can any longer reach is flash spent on a promise
# already broken. Off means the sources under compat/ are not even compiled and
# /control/ answers like any path this server does not have. The counter at
# /api/v1/system/legacy-usage stays: it is a route the page asks for, the page
# is the same bytes on every box and cannot see this switch, so it answers no
# names at all rather than going missing.
# On by default, since retiring the surface is a decision to make on what the
# counter reports, not one this switch should make first.
AC_ARG_ENABLE(legacy-api,
	AS_HELP_STRING([--disable-legacy-api], [leave the copied control API out of the program @<:@default=yes@:>@]),
	[enable_legacy_api="$enableval"],
	[enable_legacy_api="yes"])

if test "$enable_legacy_api" != "yes"; then
	AC_DEFINE(DISABLE_LEGACY_API, 1, [leave the copied control API out of the program])
fi
AM_CONDITIONAL(ENABLE_LEGACY_API, test "$enable_legacy_api" = "yes")

# Whether the program carries the new web server at all. Off is a size lever
# and nothing else: the archive is still built and the suite still holds it to
# everything it holds it to with this on, so the two configurations answer the
# same questions about the layer. What off takes away is the link and the two
# calls that start and stop it, which is what a box short of flash is paying
# for. The old server is untouched either way.
AC_ARG_ENABLE(ni-web,
	AS_HELP_STRING([--disable-ni-web], [leave the new web server out of the program @<:@default=yes@:>@]),
	[enable_ni_web="$enableval"],
	[enable_ni_web="yes"])

if test "$enable_ni_web" = "yes"; then
	AC_DEFINE(ENABLE_NI_WEB, 1, [carry the new web server in the program])
fi
AM_CONDITIONAL(ENABLE_NI_WEB, test "$enable_ni_web" = "yes")

AC_ARG_ENABLE(mcp,
	AS_HELP_STRING([--enable-mcp], [let AI clients reach the box over MCP with OAuth @<:@default=no@:>@]),
	[enable_mcp="$enableval"],
	[enable_mcp="no"])

if test "$enable_mcp" = "yes"; then
	if test "$enable_ni_web" != "yes"; then
		AC_MSG_ERROR([--enable-mcp needs the web server that --disable-ni-web leaves out])
	fi
	AC_DEFINE(ENABLE_MCP, 1, [let AI clients reach the box over MCP with OAuth])
fi
AM_CONDITIONAL(ENABLE_MCP, test "$enable_mcp" = "yes")

## For the check you must use the corresponding libtool number as version number,
## see freetype source code docs/VERSIONS.TXT
PKG_CHECK_MODULES([FREETYPE], [freetype2 >= 16.2.10], [
	echo "freetype2 >= 2.5.0 found"
], [
	echo "freetype2 >= 2.5.0 not found, use alternative search method with freetype-config"
	#AC_MSG_ERROR([freetype2 >= 2.5.0 not found])
])

# fallback to curl-config (which is ugly for cross-compilation)
if test -z "$CURL_LIBS" -a -z "$CURL_CFLAGS"; then
	TUXBOX_APPS_LIB_CONFIG(CURL,curl-config)
fi

# fallback to freetype-config (which is ugly for cross-compilation)
if test -z "$FREETYPE_LIBS" -a -z "$FREETYPE_CFLAGS"; then
	TUXBOX_APPS_LIB_CONFIG(FREETYPE,freetype-config)
	CPPFLAGS+=" $FREETYPE_CFLAGS"
	AC_MSG_CHECKING([whether FreeType version is 2.5.0 or higher])
	AC_PREPROC_IFELSE([AC_LANG_SOURCE([[
		#include <ft2build.h>
		#include FT_FREETYPE_H
		#if FREETYPE_MAJOR < 2 || (FREETYPE_MAJOR == 2 && FREETYPE_MINOR < 5)
		#error Freetype version too low.
		#endif
	]])], [
		AC_MSG_RESULT(yes)
	], [
		AC_MSG_ERROR([Need FreeType library version 2.5.0 or higher])
	])
fi

TUXBOX_APPS_LIB_PKGCONFIG(PNG,libpng)

# WebP pictures in the picture viewer, where libwebp is there
PKG_CHECK_MODULES([WEBP], [libwebp], [
	AC_DEFINE(ENABLE_WEBP, 1, [decode WebP pictures with libwebp])
	enable_webp=yes
], [
	enable_webp=no
])
AM_CONDITIONAL(ENABLE_WEBP, test "$enable_webp" = "yes")
TUXBOX_APPS_LIB_PKGCONFIG(AVFORMAT,libavformat)
TUXBOX_APPS_LIB_PKGCONFIG(AVCODEC,libavcodec)
TUXBOX_APPS_LIB_PKGCONFIG(AVUTIL,libavutil)
TUXBOX_APPS_LIB_PKGCONFIG(SIGC,sigc++-2.0)

if test "$BOXTYPE" = "armbox" -o "$BOXTYPE" = "mipsbox"; then
	TUXBOX_APPS_LIB_PKGCONFIG(SWSCALE,libswscale)
fi

if test "$BOXTYPE" = "coolstream"; then
	TUXBOX_APPS_LIB_PKGCONFIG(BLURAY,libbluray)
fi

if test "$BOXTYPE" = "generic" ||
   test "$BOXTYPE" = "coolstream" ||
   test "$BOXTYPE" = "armbox" ||
   test "$BOXTYPE" = "mipsbox"; then
	AC_DEFINE(SCREENSHOT, 1, [Define to 1 if the platform supports screenshots])
fi

AC_ARG_ENABLE(lcd4linux,
	AS_HELP_STRING([--enable-lcd4linux], [enable LCD4Linux support @<:@default=no@:>@]))
if test "$enable_lcd4linux" = "yes"; then
	AC_DEFINE(ENABLE_LCD4LINUX, 1, [enable LCD4Linux support])
fi
AM_CONDITIONAL(ENABLE_LCD4LINUX, test "$enable_lcd4linux" = "yes")

# lcd
AC_ARG_ENABLE(lcd,
	AS_HELP_STRING([--enable-lcd], [enable internal lcd support @<:@default=no@:>@]))
if test "$enable_lcd" = "yes"; then
	if test "$BOXTYPE" = "coolstream"; then
		AC_MSG_ERROR([--enable-lcd is for the CLCD of driver/lcdd.cpp; a coolstream drives its front display with driver/vfd.cpp])
	fi
	AC_DEFINE(ENABLE_LCD, 1, [enable internal lcd support])
fi
AM_CONDITIONAL(ENABLE_LCD, test "$enable_lcd" = "yes")

AC_ARG_ENABLE(graphlcd,
	AS_HELP_STRING([--enable-graphlcd], [enable GraphLCD support @<:@default=no@:>@]))
if test "$enable_graphlcd" = "yes"; then
	AC_DEFINE(ENABLE_GRAPHLCD, 1, [enable GraphLCD support])
fi
AM_CONDITIONAL(ENABLE_GRAPHLCD, test "$enable_graphlcd" = "yes")

## OpenWeather API key
# Check and configure the OpenWeather API key
AC_MSG_CHECKING([for OpenWeather API key])
AC_ARG_WITH([weather-api-key],
	AS_HELP_STRING([--with-weather-api-key=KEY], [Specify the OpenWeather API key for accessing weather information]),
	[WEATHER_API_KEY="$withval"],
	[WEATHER_API_KEY=""])

# Output the result of the OpenWeather API key check
if test -z "$WEATHER_API_KEY"; then
	result_msg="no"
else
	# Display shortened and masked OpenWeather API key
	discrete_key=`echo $WEATHER_API_KEY | cut -c1-7`
	result_msg="yes [$discrete_key***]"
fi
AC_MSG_RESULT([$result_msg])
AC_DEFINE_UNQUOTED([WEATHER_API_KEY], ["$WEATHER_API_KEY"], [OpenWeather API key])

# Configuration for used OpenWeather API version
AC_MSG_CHECKING([for OpenWeather API version])
AC_ARG_WITH([weather-api-version],
	AS_HELP_STRING([--with-weather-api-version=VERSION], [Specify the OpenWeather API version]),
	[WEATHER_API_VERSION="$withval"],
	[WEATHER_API_VERSION=""])

# Output the result of the OpenWeather API version check
if test -z "$WEATHER_API_VERSION"; then
	AC_MSG_RESULT([no])
else
	AC_MSG_RESULT([yes $WEATHER_API_VERSION])
fi
AC_DEFINE_UNQUOTED([WEATHER_API_VERSION], ["$WEATHER_API_VERSION"], [OpenWeather API version])

# Handle optional GUI managed OpenWeather API key
AC_ARG_ENABLE([weather-key-manage],
	AS_HELP_STRING([--enable-weather-key-manage], [Enable management of the OpenWeather API key via GUI @<:@default=yes@:>@]),
	[enable_weather_key_manage="$enableval"],
	[enable_weather_key_manage="yes"])

if test "$enable_weather_key_manage" = "yes"; then
	AC_DEFINE([ENABLE_WEATHER_KEY_MANAGE], 1, [Enable management of the OpenWeather API key via GUI])
fi
## END: OpenWeather API key

## TMDb API key
# Check and configure the TMDb API key
AC_MSG_CHECKING([for TMDb API key])
AC_ARG_WITH([tmdb-api-key],
	AS_HELP_STRING([--with-tmdb-api-key=KEY], [Specify the TMDb API key for accessing movie information]),
	[TMDB_API_KEY="$withval"],
	[TMDB_API_KEY=""])

# Output the result of the TMDb API key check
if test -z "$TMDB_API_KEY"; then
	result_msg="no"
else
	# Display shortened and masked TMDb API key
	discrete_key=`echo $TMDB_API_KEY | cut -c1-7`
	result_msg="yes [$discrete_key***]"
fi
AC_MSG_RESULT([$result_msg])
AC_DEFINE_UNQUOTED([TMDB_API_KEY], ["$TMDB_API_KEY"], [TMDB API key])

# Handle optional GUI managed TMDB API key
AC_ARG_ENABLE([tmdb-key-manage],
	AS_HELP_STRING([--enable-tmdb-key-manage], [Enable management of the TMDb API key via GUI @<:@default=yes@:>@]),
	[enable_tmdb_key_manage="$enableval"],
	[enable_tmdb_key_manage="yes"])

if test "$enable_tmdb_key_manage" = "yes"; then
	AC_DEFINE([ENABLE_TMDB_KEY_MANAGE], 1, [Enable management of the TMDb API key via GUI])
fi
## END: TMDb API key

## OMDb API key
# Check and configure the OMDb API key
AC_MSG_CHECKING([for OMDb API key])
AC_ARG_WITH([omdb-api-key],
	AS_HELP_STRING([--with-omdb-api-key=KEY], [Specify the OMDb API key for accessing IMDb movie information]),
	[OMDB_API_KEY="$withval"],
	[OMDB_API_KEY=""])

# Output the result of the OMDb API key check
if test -z "$OMDB_API_KEY"; then
	result_msg="no"
else
	# Display shortened and masked OMDb API key
	discrete_key=`echo $OMDB_API_KEY | cut -c1-7`
	result_msg="yes [$discrete_key***]"
fi
AC_MSG_RESULT([$result_msg])
AC_DEFINE_UNQUOTED([OMDB_API_KEY], ["$OMDB_API_KEY"], [OMDb API key])

# Handle optional GUI managed OMDb API key
AC_ARG_ENABLE([omdb-key-manage],
	AS_HELP_STRING([--enable-omdb-key-manage], [Enable management of the OMDb API key via GUI @<:@default=yes@:>@]),
	[enable_omdb_key_manage="$enableval"],
	[enable_omdb_key_manage="yes"])

if test "$enable_omdb_key_manage" = "yes"; then
	AC_DEFINE([ENABLE_OMDB_KEY_MANAGE], 1, [Enable management of the OMDb API key via GUI])
fi
## END: OMDb API key

## Shoutcast Developer ID
# Check and configure the Shoutcast Developer ID
AC_MSG_CHECKING([for Shoutcast Develper ID])
AC_ARG_WITH([shoutcast-dev-id],
	AS_HELP_STRING([--with-shoutcast-dev-id=ID], [Specify the Shoutcast Developer ID for accessing streaming service information]),
	[SHOUTCAST_DEV_ID="$withval"],
	[SHOUTCAST_DEV_ID=""])

# Output the result of the Shoutcast Developer ID check
if test -z "$SHOUTCAST_DEV_ID"; then
	result_msg="no"
else
	# Display shortened and masked Shoutcast Developer ID
	discrete_key=`echo $SHOUTCAST_DEV_ID | cut -c1-7`
	result_msg="yes [$discrete_key***]"
fi
AC_MSG_RESULT([$result_msg])
AC_DEFINE_UNQUOTED([SHOUTCAST_DEV_ID], ["$SHOUTCAST_DEV_ID"], [Shoutcast Developer ID])

# Handle optional GUI managed Shoutcast Developer ID
AC_ARG_ENABLE([shoutcast-id-manage],
	AS_HELP_STRING([--enable-shoutcast-id-manage], [Enable management of the Shoutcast Developer ID via GUI @<:@default=yes@:>@]),
	[enable_shoutcast_id_manage="$enableval"],
	[enable_shoutcast_id_manage="yes"])

if test "$enable_shoutcast_id_manage" = "yes"; then
	AC_DEFINE([ENABLE_SHOUTCAST_ID_MANAGE], 1, [Enable management of the Shoutcast Developer ID via GUI])
fi
# END: Shoutcast Developer ID

## YouTube API key
# Check and configure the YouTube API key
AC_MSG_CHECKING([for YouTube API key])
AC_ARG_WITH([youtube-api-key],
	AS_HELP_STRING([--with-youtube-api-key=KEY], [Specify the YouTube API key for accessing streaming services]),
	[YOUTUBE_API_KEY="$withval"],
	[YOUTUBE_API_KEY=""])

# Output the result of the YouTube API key check
if test -z "$YOUTUBE_API_KEY"; then
	result_msg="no"
else
	# Display shortened and masked YouTube API key
	discrete_key=`echo $YOUTUBE_API_KEY | cut -c1-7`
	result_msg="yes [$discrete_key***]"
fi
AC_MSG_RESULT([$result_msg])
AC_DEFINE_UNQUOTED([YOUTUBE_API_KEY], ["$YOUTUBE_API_KEY"], [YouTube API key])

# Handle optional GUI managed YouTube API key
AC_ARG_ENABLE([youtube-key-manage],
	AS_HELP_STRING([--enable-youtube-key-manage], [Enable management of the YouTube API key via GUI @<:@default=yes@:>@]),
	[enable_youtube_key_manage="$enableval"],
	[enable_youtube_key_manage="yes"])

if test "$enable_youtube_key_manage" = "yes"; then
	AC_DEFINE([ENABLE_YOUTUBE_KEY_MANAGE], 1, [Enable management of the YouTube API key via GUI])
fi
## END: YouTube API key

AC_ARG_ENABLE(keyboard-no-rc,
	AS_HELP_STRING([--enable-keyboard-no-rc], [enable keyboard control, disable rc control @<:@default=no@:>@]))
if test "$enable_keyboard_no_rc" = "yes"; then
	AC_DEFINE(KEYBOARD_INSTEAD_OF_REMOTE_CONTROL, 1, [enable keyboard control, disable rc control])
fi

AC_ARG_ENABLE(mdev,
	AS_HELP_STRING([--enable-mdev], [use mdev instead of broken neutrino mount hack @<:@default=no@:>@]))
if test "$enable_mdev" = "yes"; then
	AC_DEFINE(ASSUME_MDEV, 1, [use mdev instead of broken neutrino mount hack])
fi

AC_ARG_WITH([network-backend],
	AS_HELP_STRING([--with-network-backend=NAME], [what configures the wired interfaces: ifupdown or networkd @<:@default=ifupdown@:>@]),
	[network_backend="$withval"],
	[network_backend="ifupdown"])

case "$network_backend" in
	ifupdown)
		;;
	networkd)
		AC_DEFINE(NETWORK_BACKEND_NETWORKD, 1, [configure the wired interfaces through systemd-networkd])
		;;
	*)
		AC_MSG_ERROR([unknown network backend "$network_backend"])
		;;
esac
AM_CONDITIONAL(NETWORK_BACKEND_NETWORKD, test "$network_backend" = "networkd")

AC_ARG_ENABLE(iwd,
	AS_HELP_STRING([--enable-iwd], [connect to wireless networks through iwd instead of wpa_supplicant @<:@default=no@:>@]),
	[enable_iwd="$enableval"],
	[enable_iwd="no"])

if test "$enable_iwd" = "yes"; then
	AC_DEFINE(ENABLE_IWD, 1, [connect to wireless networks through iwd])
fi
AM_CONDITIONAL(ENABLE_IWD, test "$enable_iwd" = "yes")

AC_ARG_ENABLE(bluetooth,
	AS_HELP_STRING([--enable-bluetooth], [pair and connect Bluetooth devices through BlueZ @<:@default=no@:>@]),
	[enable_bluetooth="$enableval"],
	[enable_bluetooth="no"])

if test "$enable_bluetooth" = "yes"; then
	AC_DEFINE(ENABLE_BLUETOOTH, 1, [pair and connect Bluetooth devices through BlueZ])
fi
AM_CONDITIONAL(ENABLE_BLUETOOTH, test "$enable_bluetooth" = "yes")

if test "$enable_iwd" = "yes" -o "$enable_bluetooth" = "yes"; then
	PKG_CHECK_MODULES([DBUS], [dbus-1])
fi
AM_CONDITIONAL(USE_DBUS, test "$enable_iwd" = "yes" -o "$enable_bluetooth" = "yes")

AC_ARG_ENABLE(freesatepg,
	AS_HELP_STRING([--enable-freesatepg], [enable Freesat EPG code @<:@default=no@:>@]))
if test "$enable_freesatepg" = "yes"; then
	AC_DEFINE(ENABLE_FREESATEPG, 1, [enable Freesat EPG code])
fi

AC_ARG_ENABLE(viasatepg,
	AS_HELP_STRING([--enable-viasatepg], [enable ViaSat EPG code @<:@default=no@:>@]))
if test "$enable_viasatepg" = "yes"; then
	AC_DEFINE(ENABLE_VIASATEPG, 1, [enable ViaSat EPG code])
fi

AC_ARG_ENABLE(fastscan,
	AS_HELP_STRING([--enable-fastscan], [enable fastscan code @<:@default=no@:>@]))
if test "$enable_fastscan" = "yes"; then
	AC_DEFINE(ENABLE_FASTSCAN, 1, [enable fastscan code])
fi
AM_CONDITIONAL(ENABLE_FASTSCAN, test "$enable_fastscan" = "yes")

AC_ARG_ENABLE(aitscan,
	AS_HELP_STRING([--enable-aitscan], [enable Application Information Table support @<:@default=yes@:>@]),
	[enable_aitscan="$enableval"],
	[enable_aitscan="yes"])

if test "$enable_aitscan" = "yes"; then
	AC_DEFINE(ENABLE_AITSCAN, 1, [enable Application Information Table support])
fi
AM_CONDITIONAL(ENABLE_AITSCAN, test "$enable_aitscan" = "yes")

AC_ARG_ENABLE(giflib,
	AS_HELP_STRING([--enable-giflib], [use giflib instead of libungif @<:@default=no@:>@]))
if test "$enable_giflib" = "yes"; then
	AC_DEFINE(ENABLE_GIFLIB, 1, [use giflib instead of libungif])
fi
AM_CONDITIONAL(ENABLE_GIFLIB, test "$enable_giflib" = "yes")
# the unit tests read GIF pictures with the one of the two that is there
AC_CHECK_LIB(gif, DGifOpenFileName, [TEST_GIF_LIBS=-lgif], [TEST_GIF_LIBS=-lungif])
AC_SUBST(TEST_GIF_LIBS)

AC_ARG_ENABLE(pugixml,
	AS_HELP_STRING([--enable-pugixml], [use pugixml instead of xmltree @<:@default=no@:>@]))
if test "$enable_pugixml" = "yes"; then
	AC_DEFINE(USE_PUGIXML, 1, [use pugixml instead of xmltree])
fi
AM_CONDITIONAL(USE_PUGIXML, test "$enable_pugixml" = "yes")

AC_ARG_ENABLE(flac,
	AS_HELP_STRING([--enable-flac], [enable FLAC support @<:@default=no@:>@]))
if test "$enable_flac" = "yes"; then
	AC_DEFINE(ENABLE_FLAC, 1, [enable FLAC support])
fi
AM_CONDITIONAL(ENABLE_FLAC, test "$enable_flac" = "yes")

AC_ARG_ENABLE(upnp,
	AS_HELP_STRING([--enable-upnp], [enable UPNP support @<:@default=yes@:>@]),
	[enable_upnp="$enableval"],
	[enable_upnp="yes"])

if test "$enable_upnp" = "yes"; then
	AC_DEFINE(ENABLE_UPNP, 1, [enable UPNP support])
fi
AM_CONDITIONAL(ENABLE_UPNP, test "$enable_upnp" = "yes")

AC_ARG_ENABLE(arm-acc,
	AS_HELP_STRING([--enable-arm-acc], [enable arm hardware acceleration @<:@default=yes@:>@]]),
	[enable_arm_acc="$enableval"],
	[enable_arm_acc="yes"])

if test "$enable_arm_acc" = "yes"; then
	AC_DEFINE(ENABLE_ARM_ACC, 1, [enable arm hardware acceleration])
fi
AM_CONDITIONAL(ENABLE_ARM_ACC, test "$enable_arm_acc" = "yes")

AC_ARG_ENABLE(mips-acc,
	AS_HELP_STRING([--enable-mips-acc], [enable mips hardware acceleration @<:@default=yes@:>@]]),
	[enable_mips_acc="$enableval"],
	[enable_mips_acc="yes"])

if test "$enable_mips_acc" = "yes"; then
	AC_DEFINE(ENABLE_MIPS_ACC, 1, [enable mips hardware acceleration])
fi
AM_CONDITIONAL(ENABLE_MIPS_ACC, test "$enable_mips_acc" = "yes")

AC_ARG_ENABLE(extupdate,
	AS_HELP_STRING([--enable-extupdate], [enable extended update routine @<:@default=no@:>@]))
if test "$enable_extupdate" = "yes"; then
	AC_DEFINE(ENABLE_EXTUPDATE, 1, [enable extended update routine])
fi
AM_CONDITIONAL(ENABLE_EXTUPDATE, test "$enable_extupdate" = "yes")

AC_ARG_ENABLE(pkg-management,
	AS_HELP_STRING([--enable-pkg-management], [enable gui package management @<:@default=no@:>@]))
if test "$enable_pkg_management" = "yes"; then
	AC_DEFINE(ENABLE_PKG_MANAGEMENT, 1, [enable package management])
fi
AM_CONDITIONAL(ENABLE_PKG_MANAGEMENT, test "$enable_pkg_management" = "yes")

AC_ARG_ENABLE(lua,
	AS_HELP_STRING([--enable-lua], [enable Lua support @<:@default=yes@:>@]),
	[enable_lua="$enableval"],
	[enable_lua="yes"])

AC_ARG_WITH([lua-provider],
	AS_HELP_STRING([--with-lua-provider=PROVIDER],
		[select Lua backend @<:@auto|luajit|lua; default=auto@:>@]),
	[lua_provider="$withval"],
	[lua_provider="auto"])

case "$lua_provider" in
	auto|luajit|lua)
		;;
	*)
		AC_MSG_ERROR([invalid Lua provider '$lua_provider', use auto, luajit or lua])
		;;
esac

if test "$enable_lua" = "yes"; then
	AC_DEFINE(ENABLE_LUA, 1, [include Lua support])
	PKG_CHECK_MODULES(SYSLUA, lua, HSYSLUA="yes", HSYSLUA="no")
	PKG_CHECK_MODULES(LUAJIT, luajit, HLUAJIT="yes", HLUAJIT="no")

	if test "x$lua_provider" = "xluajit"; then
		if test "x$HLUAJIT" != "xyes"; then
			AC_MSG_ERROR([requested Lua provider 'luajit' not found])
		fi
		selected_lua_provider="luajit"
	elif test "x$lua_provider" = "xlua"; then
		if test "x$HSYSLUA" != "xyes"; then
			AC_MSG_ERROR([requested Lua provider 'lua' not found])
		fi
		selected_lua_provider="lua"
	elif test "x$HLUAJIT" = "xyes"; then
		selected_lua_provider="luajit"
	elif test "x$HSYSLUA" = "xyes"; then
		selected_lua_provider="lua"
	else
		selected_lua_provider="static-lua"
	fi

	if test "x$selected_lua_provider" = "xluajit"; then
		LUA_CFLAGS="$LUAJIT_CFLAGS"
		LUA_LIBS="$LUAJIT_LIBS"
		AC_DEFINE(LUA_COMPAT_5_2, 1, [needed for build with lua 5.1])
	elif test "x$selected_lua_provider" = "xlua"; then
		LUA_CFLAGS="$SYSLUA_CFLAGS"
		LUA_LIBS="$SYSLUA_LIBS"
		AC_DEFINE(LUA_COMPAT_5_2, 0, [needed for build with lua 5.1])
	else
		AC_MSG_WARN([Lua modules not found via pkg-config, assuming static lua in linker path])
		LUA_CFLAGS=""
		LUA_LIBS="-llua -ldl"
		AC_DEFINE(STATIC_LUAPOSIX, 1, [Define to 1 for static lua build.])
		AC_DEFINE(LUA_COMPAT_5_2, 0, [needed for build with lua 5.1])
	fi
	AC_MSG_NOTICE([Using Lua provider: $selected_lua_provider])
fi
AM_CONDITIONAL(ENABLE_LUA, test "$enable_lua" = "yes")

# Python support is off unless it is asked for: the interpreter has to be on
# the box for the bindings to have anything to run in, and a build that
# turns it on against a box without one produces a program that will not
# start. A build that wants it says so, and is then held to it.
AC_ARG_ENABLE(python,
	AS_HELP_STRING([--enable-python], [enable Python support @<:@default=no@:>@]),
	[enable_python="$enableval"],
	[enable_python="no"])

PYTHON_CFLAGS=""
PYTHON_LIBS=""

if test "$enable_python" = "yes"; then
	AC_DEFINE(ENABLE_PYTHON, 1, [include Python support])
	PKG_CHECK_MODULES(PYTHON, python3-embed, HPYTHON="yes", HPYTHON="no")
	if test "x$HPYTHON" != "xyes"; then
		AC_MSG_ERROR([requested Python support, but python3-embed was not found])
	fi
	HPYTHON_VERSION=`$PKG_CONFIG --modversion python3-embed 2>/dev/null`
	AC_MSG_NOTICE([Using Python: python3-embed $HPYTHON_VERSION])
fi
AM_CONDITIONAL(ENABLE_PYTHON, test "$enable_python" = "yes")

AC_ARG_ENABLE(cleanup,
	AS_HELP_STRING([--enable-cleanup], [enable cleanup on exit @<:@default=no@:>@]))
if test "$enable_cleanup" = "yes"; then
	AC_DEFINE(EXIT_CLEANUP, 1, [enable cleanup on exit])
fi

AC_ARG_ENABLE(pip,
	AS_HELP_STRING([--enable-pip], [enable picture in picture support @<:@default=no@:>@]))
if test "$enable_pip" = "yes"; then
	AC_DEFINE(ENABLE_PIP, 1, [enable picture in picture support])
fi
AM_CONDITIONAL(ENABLE_PIP, test "$enable_pip" = "yes")

case "$BOXMODEL" in
	vusolo4k|vuduo4k|vuduo4kse|vuultimo4k|vuuno4k|vuuno4kse)
		AC_ARG_ENABLE(quadpip,
			AS_HELP_STRING([--enable-quadpip], [enable quad picture in picture support @<:@default=no@:>@]))
		if test "$enable_quadpip" = "yes"; then
			AC_DEFINE(ENABLE_QUADPIP, 1, [enable quad picture in picture support])
		fi

		AS_IF(test "$enable_quadpip" = "yes" -a "$enable_pip" != "yes",
			AC_MSG_ERROR([--enable-quadpip depends on --enable-pip]))
	;;
esac
AM_CONDITIONAL(ENABLE_QUADPIP, test "$enable_quadpip" = "yes")

AC_ARG_ENABLE(dynamicdemux,
	AS_HELP_STRING([--enable-dynamicdemux], [enable dynamic demux @<:@default=no@:>@]))
if test "$enable_dynamicdemux" = "yes"; then
	AC_DEFINE(DYNAMIC_DEMUX, 1, [enable dynamic demux])
fi

AC_ARG_ENABLE(audioplayer,
	AS_HELP_STRING([--enable-audioplayer], [enable the audio player and internet radio @<:@default=no@:>@]))
if test "$enable_audioplayer" = "yes"; then
	AC_DEFINE(ENABLE_AUDIOPLAYER, 1, [enable the audio player and internet radio])
fi
AM_CONDITIONAL(ENABLE_AUDIOPLAYER, test "$enable_audioplayer" = "yes")

AC_ARG_ENABLE(fribidi,
	AS_HELP_STRING([--enable-fribidi], [enable fribidi support @<:@default=no@:>@]))
if test "$enable_fribidi" = "yes"; then
	AC_DEFINE(ENABLE_FRIBIDI, 1, [enable fribidi support])
fi
AM_CONDITIONAL(ENABLE_FRIBIDI, test "$enable_fribidi" = "yes")

AC_ARG_ENABLE(unit-tests,
	AS_HELP_STRING([--enable-unit-tests],[build host-side unit tests, native builds only]),
	,[enable_unit_tests=no])
AM_CONDITIONAL(ENABLE_UNIT_TESTS, test "$enable_unit_tests" = "yes")

# default theme
AC_ARG_WITH(default-theme,
	AS_HELP_STRING([--with-default-theme=THEMENAME], [default theme for gui @<:@default is empty@:>@]),
	[default_theme="$withval"],
	[default_theme=""])
AC_DEFINE_UNQUOTED([DEFAULT_THEME], ["$default_theme"], [default theme for gui])

# default oled theme
AC_ARG_WITH(default-oled-theme,
	AS_HELP_STRING([--with-default-oled-theme=THEMENAME], [default theme for oled @<:@default is empty@:>@]),
	[default_oled_theme="$withval"],
	[default_oled_theme=""])
AC_DEFINE_UNQUOTED([DEFAULT_OLED_THEME], ["$default_oled_theme"], [default theme for oled])

AC_ARG_ENABLE(change-osd-resolution,
	AS_HELP_STRING([--enable-change-osd-resolution], [enable to change osd resolution @<:@default=yes@:>@]]),
	[enable_change_osd_resolution="$enableval"],
	[enable_change_osd_resolution="yes"])

# BOXMODELs that *not* allows to change osd resolution
case "$BOXMODEL" in
	hd1)
		if test "$enable_change_osd_resolution" = "yes"; then
			AC_MSG_WARN([--enable-change-osd-resolution=yes is not allowed for boxmodel $BOXMODEL])
			enable_change_osd_resolution="no"
		fi
	;;
esac

if test "$enable_change_osd_resolution" = "yes"; then
	AC_DEFINE(ENABLE_CHANGE_OSD_RESOLUTION, 1, [enable to change osd resolution])
fi
AM_CONDITIONAL(ENABLE_CHANGE_OSD_RESOLUTION, test "$enable_change_osd_resolution" = "yes")

AC_ARG_ENABLE(softcsa,
	AS_HELP_STRING([--enable-softcsa], [enable software descrambling via libdvbcsa @<:@default=no@:>@]))
if test "$enable_softcsa" = "yes"; then
	AC_DEFINE(HAVE_SOFTCSA, 1, [enable software descrambling via libdvbcsa])
fi
AM_CONDITIONAL(ENABLE_SOFTCSA, test "$enable_softcsa" = "yes")

# BOXTYPEs that *not* allows softcsa
case "$BOXTYPE" in
	coolstream)
		if test "$enable_softcsa" = "yes"; then
			AC_MSG_WARN([--enable-softcsa=yes is not allowed for boxtype $BOXTYPE])
			enable_softcsa="no"
		fi
	;;
esac

if test "$enable_softcsa" = "yes"; then
	PKG_CHECK_MODULES([DVBCSA], [libdvbcsa])
fi

AC_ARG_WITH(stb-hal-includes,
	AS_HELP_STRING([--with-stb-hal-includes=PATH], [path to libstb-hal includes [[NONE]]]),
	[STB_HAL_INC="$withval"],
	[STB_HAL_INC=""])

AC_ARG_WITH(stb-hal-build,
	AS_HELP_STRING([--with-stb-hal-build=PATH], [path where libstb-hal is built [[NONE]]]),
	[STB_HAL_LIB="-L$withval"],
	[STB_HAL_LIB=""])

AC_ARG_WITH(libcoolstream-static-dir,
	AS_HELP_STRING([--with-libcoolstream-static-dir=PATH], [path to static libcoolstream [[NONE]]]),
	[LIBCOOLSTREAM_STATIC_DIR="$withval"],
	[LIBCOOLSTREAM_STATIC_DIR=""])

AC_ARG_ENABLE(libcoolstream-static,
	AS_HELP_STRING([--enable-libcoolstream-static], [libcoolstream static linked for testing @<:@default=no@:>@]))
AM_CONDITIONAL(ENABLE_LIBCOOLSTREAM_STATIC, test "$enable_libcoolstream_static" = "yes")

# libstb-hal brings the headers for every box, libcoolstream's among them, and
# on a coolstream get_hwcaps(); the rest of the hardware there is libcoolstream.
if test "$STB_HAL_INC" = ""; then
	AC_MSG_ERROR([need libstb-hal includes path with --with-stb-hal-includes=...])
fi
# libcoolstream's headers are beside include, in libstb-hal's libcoolstream/
STB_HAL_CST="$STB_HAL_INC/../libcoolstream"
AC_SUBST(STB_HAL_CST)
# The unit tests read them on every box, both series: some screens state their
# choices under names only audio_cs.h and video_cs.h declare.
if test "$enable_unit_tests" = "yes"; then
	for cst_header in hd1/cs_api.h hd1/audio_cs.h hd1/video_cs.h hd2/cs_api.h hd2/audio_cs.h hd2/video_cs.h; do
		if test ! -r "$STB_HAL_CST/$cst_header"; then
			AC_MSG_ERROR([no libcoolstream header $cst_header in $STB_HAL_CST for the unit tests, libstb-hal too old?])
		fi
	done
fi

if test "$BOXTYPE" = "coolstream"; then
	CST_INC="$STB_HAL_CST/$BOXMODEL"
	if test ! -e "$CST_INC/cs_api.h"; then
		AC_MSG_ERROR([no libcoolstream headers in $CST_INC, libstb-hal too old?])
	fi
	if test "$BOXMODEL" = "hd1"; then
		if test -e "$CST_INC/nevis_ir.h"; then
			AC_DEFINE(HAVE_COOLSTREAM_NEVIS_IR_H, 1, [Define to 1 if you have the <nevis_ir.h> header file.])
		fi
	elif test "$BOXMODEL" = "hd2"; then
		if test -e "$CST_INC/cs_ir_generic.h"; then
			AC_DEFINE(HAVE_COOLSTREAM_CS_IR_GENERIC_H, 1, [Define to 1 if you have the <cs_ir_generic.h> header file.])
		fi
		if test -e "$CST_INC/cs_frontpanel.h"; then
			AC_DEFINE(HAVE_COOLSTREAM_CS_FRONTPANEL_H, 1, [Define to 1 if you have the <cs_frontpanel.h> header file.])
		fi
	fi
	# libcoolstream's headers first: libstb-hal has some of the same names
	# for the other boxes. Its audio_hal.h, dmx_hal.h and the others include
	# libcoolstream's on a coolstream.
	HWLIB_CFLAGS="-I$CST_INC -I$STB_HAL_INC"
else
	HWLIB_CFLAGS="-I$STB_HAL_INC"
fi

# uclibc
AM_CONDITIONAL(HAVE_UCLIBC, $CC --version | grep -q "uclibc")

# hack, so that framebuffer.h does not need to be included everywhere...
AC_DEFINE(fb_pixel_t, uint32_t, [hack, so that framebuffer.h does not need to be included everywhere...])

# hack to define a short filename also for out-of-tree build
if test `dirname $0` = `pwd` || test "$0" = ./configure; then
	HWLIB_CFLAGS="$HWLIB_CFLAGS "'-D__file__=__FILE__'
	HWLIB_CFLAGS="$HWLIB_CFLAGS "'-D__path_file__=__FILE__'
else
	HWLIB_CFLAGS="$HWLIB_CFLAGS "'-D__file__="\"$(subst $(abspath $(srcdir))/,,$(abspath $<))\""'
	HWLIB_CFLAGS="$HWLIB_CFLAGS "'-D__path_file__="\"$(subst $(abspath $(top_srcdir))/,,$(abspath $<))\""'
fi

AC_SUBST(HWLIB_CFLAGS)
AC_SUBST(FREETYPE_CFLAGS)
AC_SUBST(FREETYPE_LIBS)
AC_SUBST(VORBISIDEC_CFLAGS)
AC_SUBST(VORBISIDEC_LIBS)
AC_SUBST(STB_HAL_INC)
AC_SUBST(STB_HAL_LIB)
AC_SUBST(LUA_CFLAGS)
AC_SUBST(LUA_LIBS)
AC_SUBST(PYTHON_CFLAGS)
AC_SUBST(PYTHON_LIBS)
AC_SUBST(BLURAY_LIBS)
AC_SUBST(LIBCOOLSTREAM_STATIC_DIR)

# Makefiles
AC_CONFIG_FILES([
Makefile
data/Makefile
data/client-scripts/Makefile
data/client-scripts/luaclient/Makefile
data/client-scripts/luaclient/nlab/Makefile
data/client-scripts/pyclient/Makefile
data/client-scripts/pyclient/npab/Makefile
data/config/Makefile
data/control/Makefile
data/fonts/Makefile
data/httpd-scripts/Makefile
data/icons/Makefile
data/icons/buttons/Makefile
data/icons/filetypes/Makefile
data/icons/headers/Makefile
data/icons/hints/Makefile
data/icons/hourglass/Makefile
data/icons/locale/Makefile
data/icons/movieplayer/Makefile
data/icons/radar/Makefile
data/icons/slider/Makefile
data/icons/status/Makefile
data/icons/status/ca/Makefile
data/icons/status/camd/Makefile
data/icons/status/channel/Makefile
data/icons/status/info/Makefile
data/icons/status/markers/Makefile
data/icons/status/various/Makefile
data/icons/various/Makefile
data/icons/weather/Makefile
data/inetradio/Makefile
data/initial/Makefile
data/iso-codes/Makefile
data/lcd/Makefile
data/lcd/clock/Makefile
data/lcd/icons/Makefile
data/logos/Makefile
data/license/Makefile
data/locale/Makefile
data/oled/Makefile
data/oled/fonts/Makefile
data/oled/icons/Makefile
data/oled/icons/clock/Makefile
data/oled/icons/weather/Makefile
data/oled/themes/Makefile
data/oled/themes/220x176/Makefile
data/oled/themes/400x240/Makefile
data/oled/themes/480x320/Makefile
data/oled/themes/800x480/Makefile
data/ni-web/Makefile
data/ni-web/ai/Makefile
data/ni-web/app/Makefile
data/ni-web/fonts/Makefile
data/ni-web/info/Makefile
data/ni-web/swagger/Makefile
data/pictures/Makefile
data/pictures/backgrounds/Makefile
data/pictures/screensaver/Makefile
data/policy/Makefile
data/scripts/Makefile
data/themes/Makefile
data/themes/Grey-3.0/Makefile
data/themes/Grey-3.0/icons/Makefile
data/themes/Grey-3.0/icons/buttons/Makefile
data/themes/Grey-Blue/Makefile
data/themes/Grey-Blue/icons/Makefile
data/themes/Grey-Blue/icons/buttons/Makefile
data/themes/Meridian/Makefile
data/themes/Meridian/icons/Makefile
data/themes/Meridian/icons/buttons/Makefile
data/themes/Neutrino-3.0/Makefile
data/themes/Neutrino-3.0/icons/Makefile
data/themes/Neutrino-3.0/icons/buttons/Makefile
data/themes/Olive-3.0/Makefile
data/themes/Olive-3.0/icons/Makefile
data/themes/Olive-3.0/icons/buttons/Makefile
data/weather/Makefile
data/webradio/Makefile
data/webtv/Makefile
data/zapit/Makefile
lib/Makefile
lib/connection/Makefile
lib/jsoncpp/Makefile
lib/libconfigfile/Makefile
lib/liblcddisplay/Makefile
lib/libdvbsub/Makefile
lib/libeventserver/Makefile
lib/libmd5sum/Makefile
lib/libnet/Makefile
lib/libtuxtxt/Makefile
lib/libupnpclient/Makefile
lib/luaclient/Makefile
lib/pyclient/Makefile
lib/sectionsdclient/Makefile
lib/timerdclient/Makefile
lib/xmltree/Makefile
src/Makefile
src/coreapi/Makefile
src/daemonc/Makefile
src/driver/Makefile
src/driver/audiodec/Makefile
src/driver/glcd/Makefile
src/driver/pictureviewer/Makefile
src/driver/softcsa/Makefile
src/eitd/Makefile
src/gui/Makefile
src/gui/bedit/Makefile
src/gui/components/Makefile
src/gui/lua/Makefile
src/gui/python/Makefile
src/gui/moviedb/Makefile
src/gui/moviebrowser/Makefile
src/gui/opkg/Makefile
src/gui/widget/Makefile
src/gui/widget/yaft/Makefile
src/httpd/Makefile
src/scriptapi/Makefile
src/system/Makefile
src/system/mtdutils/Makefile
src/system/mtdutils/lib/Makefile
src/timerd/Makefile
src/tools/Makefile
src/zapit/Makefile
src/zapit/client/Makefile
test/Makefile
test/unit/Makefile
test/web/Makefile
])

# Migration script
AC_CONFIG_FILES([
data/scripts/migration.sh
])

# Backup scripts
AC_CONFIG_FILES([
data/scripts/backup.sh
data/scripts/restore.sh
data/scripts/backup_flash.sh
data/scripts/restore_flash.sh
])

if test "$BOXTYPE" = "generic"; then
	AC_CONFIG_FILES([
	data/scripts/neutrino.sh
	])
fi

# Backup configs
AC_CONFIG_FILES([
data/config/settingsupdate.conf
data/config/tobackup.conf
])

# Themes
AC_CONFIG_FILES([
data/themes/Material_Blue-Grey.theme
])

# Oled themes
AC_CONFIG_FILES([
data/oled/themes/220x176/Default.otheme
data/oled/themes/400x240/Default.otheme
data/oled/themes/480x320/Default.otheme
data/oled/themes/480x320/Advanced.otheme
data/oled/themes/480x320/Easy.otheme
data/oled/themes/480x320/Medium.otheme
data/oled/themes/480x320/Simple.otheme
data/oled/themes/480x320/Weather.otheme
data/oled/themes/800x480/Default.otheme
])

AC_OUTPUT
