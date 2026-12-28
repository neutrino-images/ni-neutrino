# The warnings are on for the same reason they are on in the layer under
# test: a table written as an aggregate that stops short of the last member
# leaves the rest zero and says nothing, and this is the other side that
# writes such tables. That one is an error rather than a warning, because a
# warning in a parallel build scrolls past and the build still succeeds, and a
# guard that does not stop anything is not a guard.
AM_CXXFLAGS = -fno-rtti -fexceptions -std=c++11 -Wall -Wextra -Werror=missing-field-initializers

AM_CPPFLAGS = \
	-D__STDC_FORMAT_MACROS \
	-D__STDC_LIMIT_MACROS \
	-I$(srcdir) \
	-I$(top_builddir) \
	-I$(top_srcdir) \
	-I$(top_srcdir)/src \
	-I$(top_srcdir)/src/include \
	-I$(top_srcdir)/lib \
	-I$(top_srcdir)/lib/connection \
	-I$(top_srcdir)/lib/libeventserver \
	-I$(top_srcdir)/lib/libconfigfile \
	-I$(top_srcdir)/lib/timerdclient \
	-DCOREAPI_PAIRS_FILE='"$(abs_builddir)/settings-pairs.txt"' \
	-DCOREAPI_PAIRS_BUILT_FILE='"$(abs_builddir)/settings-pairs-built.txt"' \
	-DCOREAPI_LOAD_VALUES_INC='"$(abs_builddir)/settings-load-values.inc"' \
	-DCOREAPI_ELEMENTS_FILE='"$(abs_builddir)/settings-elements.txt"' \
	-DCOREAPI_ELEMENT_NAMES_INC='"$(abs_builddir)/settings-element-names.inc"' \
	-DCOREAPI_KEYS_FILE='"$(abs_builddir)/settings-keys.txt"' \
	-DCOREAPI_BOUNDS_FILE='"$(abs_builddir)/settings-bounds.txt"' \
	-DCOREAPI_LOCALES_FILE='"$(abs_builddir)/settings-locales.txt"' \
	-DCOREAPI_CHOICES_FILE='"$(abs_builddir)/settings-choices.txt"' \
	-DCOREAPI_LABELS_FILE='"$(abs_builddir)/settings-labels.txt"' \
	-DCOREAPI_GROUPS_FILE='"$(abs_builddir)/settings-groups.txt"' \
	-DCOREAPI_ERRORCODES_FILE='"$(abs_builddir)/errorcodes.txt"' \
	-DCOREAPI_STATUSES_FILE='"$(abs_builddir)/statuses.txt"' \
	-DHTTPD_CODES_FILE='"$(abs_builddir)/httpcodes.txt"' \
	-DCOREAPI_ENUM_SCRIPT='"$(srcdir)/scan/extract-enum.sh"' \
	-DCOREAPI_COUNTS_FILE='"$(srcdir)/support/counts.txt"' \
	-DCOREAPI_COUNTS_ACTUAL='"$(abs_builddir)/counts.actual"' \
	-DCOREAPI_ANSWERS_ACTUAL='"$(abs_builddir)/answers.actual"' \
	-DCOREAPI_PART_DIR='"$(abs_builddir)"' \
	-DCOREAPI_PART_SECONDS='"$(srcdir)/support/part-seconds.txt"' \
	-DCOREAPI_PHASE_SEAMS_FILE='"$(srcdir)/scan/apply-phase-seams.txt"' \
	-DNI_WEB_OLD_CONF='"$(top_srcdir)/src/httpd/nhttpd.conf.in"' \
	-DNI_WEB_PAGE_DIR='"$(top_srcdir)/data/ni-web"' \
	-DCOREAPI_LANGUAGE_TABLE='"$(top_srcdir)/data/iso-codes/iso-639.tab"' \
	-DNI_WEB_OPENAPI_DUMP='"$(abs_builddir)/openapi.json"' \
	@MHD_CFLAGS@ \
	@HWLIB_CFLAGS@
	@HWLIB_CFLAGS@ \
	@PNG_CFLAGS@

AUTOMAKE_OPTIONS = subdir-objects

if USE_PUGIXML
PUGIXML_LIBS = -lpugixml
endif

# Named in both configurations, so the orphan check knows each file.
MCP_CORE_TESTS = \
	httpd/mcp/mcpfakes.h \
	httpd/mcp/test_mcp_admit.cpp \
	httpd/mcp/test_mcp_callrunner.cpp \
	httpd/mcp/test_mcp_headers.cpp \
	httpd/mcp/test_mcp_jsonrpc.cpp \
	httpd/mcp/test_mcp_protocol.cpp \
	httpd/mcp/test_mcp_ratelimit.cpp \
	httpd/mcp/test_mcp_server.cpp \
	httpd/mcp/test_mcp_toolerror.cpp \
	httpd/mcp/test_mcp_tools.cpp

MCP_TOOL_TESTS = \
	httpd/mcp/test_mcp_boxtools.cpp \
	httpd/mcp/test_mcp_composed_read.cpp \
	httpd/mcp/test_mcp_composed_write.cpp \
	httpd/mcp/test_mcp_flagkinds.cpp \
	httpd/mcp/test_mcp_guard.cpp \
	httpd/mcp/test_mcp_image.cpp \
	httpd/mcp/test_mcp_picture.cpp \
	httpd/mcp/test_mcp_problem.cpp \
	httpd/mcp/test_mcp_refusals.cpp \
	httpd/mcp/test_mcp_routetools.cpp \
	httpd/mcp/test_mcp_schema.cpp \
	httpd/mcp/test_mcp_toolgen.cpp \
	httpd/mcp/toolcaller.h

MCP_EXPOSURE_TESTS = \
	httpd/mcp/test_aiguides.cpp \
	httpd/mcp/test_aisettings.cpp \
	httpd/mcp/test_aitotp.cpp \
	httpd/mcp/test_exposure.cpp \
	httpd/mcp/test_exposure_config.cpp \
	httpd/mcp/test_exposure_gate.cpp \
	httpd/mcp/test_mcp_allowlist.cpp

# Which test files exercise the tool-group table, in mcp/ and in oauth/.
MCP_GROUP_TESTS = \
	httpd/mcp/test_mcp_groups.cpp \
	httpd/oauth/test_oauth_groups.cpp

OAUTH_TESTS = \
	httpd/oauth/oauthtest.h \
	httpd/oauth/test_oauth_api.cpp \
	httpd/oauth/test_oauth_authorize.cpp \
	httpd/oauth/test_oauth_cimd.cpp \
	httpd/oauth/test_oauth_consent.cpp \
	httpd/oauth/test_oauth_flow.cpp \
	httpd/oauth/test_oauth_limits.cpp \
	httpd/oauth/test_oauth_metadata.cpp \
	httpd/oauth/test_oauth_persist.cpp \
	httpd/oauth/test_oauth_register.cpp \
	httpd/oauth/test_oauth_scopes.cpp \
	httpd/oauth/test_oauth_store.cpp \
	httpd/oauth/test_oauth_surface.cpp \
	httpd/oauth/test_oauth_token.cpp \
	httpd/oauth/test_oauth_tokens.cpp \
	httpd/oauth/test_oauth_totp.cpp \
	httpd/oauth/test_oauth_twofactor.cpp \
	httpd/oauth/test_oauth_uri.cpp \
	httpd/oauth/test_oauth_verify.cpp

MCP_TEST_SOURCES = \
	httpd/mcp/test_mcp_contract.cpp \
	httpd/mcp/test_mcp_wired.cpp \
	$(MCP_CORE_TESTS) \
	$(MCP_TOOL_TESTS) \
	$(MCP_EXPOSURE_TESTS) \
	$(OAUTH_TESTS) \
	$(MCP_GROUP_TESTS)

# The UPnP client is only built with --enable-upnp.
UPNP_TEST_SOURCES = \
	lib/libupnpclient/test_upnpclient.cpp

if ENABLE_UPNP
UPNP_TESTS = $(UPNP_TEST_SOURCES)
UPNP_LIBS = $(top_builddir)/lib/libupnpclient/libupnpclient.a
endif

# The Python binding is only built with --enable-python. Its argument
# readers use nothing but the interpreter.
PYTHON_TEST_SOURCES = \
	gui/python/test_pyargs.cpp

if ENABLE_PYTHON
PYTHON_TESTS = $(PYTHON_TEST_SOURCES)
PYTHON_TEST_LIBS = $(top_builddir)/src/gui/python/pyargs.o $(PYTHON_LIBS)
AM_CPPFLAGS += $(PYTHON_CFLAGS)
endif

if ENABLE_MCP
MCP_TESTS = $(MCP_TEST_SOURCES)
AM_CPPFLAGS += -DCOREAPI_COUNTS_OVERLAY='"$(srcdir)/support/counts-mcp.txt"'
endif

check_PROGRAMS = coreapi_tests

coreapi_tests_SOURCES = \
	support/main.cpp \
	coreapi/test_archive.cpp \
	coreapi/test_playback.cpp \
	coreapi/test_result.cpp \
	coreapi/test_editgate.cpp \
	lib/connection/test_acceptretry.cpp \
	lib/connection/test_basicclient.cpp \
	lib/connection/test_basicserver.cpp \
	lib/connection/test_basicsocket.cpp \
	lib/libconfigfile/test_configfile.cpp \
	lib/libnet/test_defaultroute.cpp \
	lib/libmd5sum/test_md5.cpp \
	lib/sectionsdclient/test_channelevent.cpp \
	coreapi/test_channelsource.cpp \
	zapit/test_zapitchannel_copy.cpp \
	zapit/test_zapitchannel_epg.cpp \
	zapit/test_zapitchannel_pmt.cpp \
	coreapi/test_channelstreams.cpp \
	zapit/test_bouquetname.cpp \
	zapit/test_fbc.cpp \
	zapit/test_unicable_check.cpp \
	zapit/test_zapitclient_getpids.cpp \
	zapit/test_zapitclient_bouquetwrite.cpp \
	zapit/test_zapitclient_await.cpp \
	zapit/test_snrscale.cpp \
	zapit/test_bouquetfreq.cpp \
	zapit/test_livetp.cpp \
	zapit/test_ca_pids.cpp \
	system/test_atomicfile.cpp \
	system/test_heldmessages.cpp \
	system/test_name_ending.cpp \
	system/test_listedfetch.cpp \
	system/test_download_whole.cpp \
	system/test_typedname.cpp \
	system/test_screenshotname.cpp \
	system/test_plugincfgname.cpp \
	system/test_safemkdir.cpp \
	system/test_fileext.cpp \
	system/test_statfsunit.cpp \
	system/test_tostring.cpp \
	system/test_shellword.cpp \
	system/test_proxyaddress.cpp \
	system/test_urlforlog.cpp \
	system/test_stopsignal.cpp \
	system/test_recordname.cpp \
	system/test_m3u.cpp \
	driver/test_audioplay.cpp \
	driver/test_postmsg.cpp \
	driver/test_eventframe.cpp \
	driver/test_tsaudiotype.cpp \
	driver/test_eventaccept.cpp \
	driver/test_pinrules.cpp \
	driver/test_streamformat.cpp \
	driver/test_recordtuner.cpp \
	driver/test_keyrepeat.cpp \
	driver/test_picsize.cpp \
	coreapi/test_eventbus.cpp \
	coreapi/test_messagebridge.cpp \
	coreapi/test_channels.cpp \
	coreapi/test_bouquetedit.cpp \
	coreapi/test_bouquetorder.cpp \
	coreapi/test_epg.cpp \
	coreapi/test_timers.cpp \
	coreapi/test_commandsink.cpp \
	coreapi/test_postpayload.cpp \
	coreapi/test_system.cpp \
	coreapi/test_tuner.cpp \
	coreapi/test_plugins.cpp \
	coreapi/test_recordings.cpp \
	coreapi/test_rc.cpp \
	coreapi/test_screenshot.cpp \
	coreapi/test_shellcontract.cpp \
	system/test_mysystem.cpp \
	system/test_httptool.cpp \
	system/test_remotetimer.cpp \
	timerd/test_timerwake.cpp \
	timerd/test_timerclock.cpp \
	timerd/test_timerepg.cpp \
	lib/timerdclient/test_timerdannounce.cpp \
	lib/timerdclient/test_timerdclient.cpp \
	coreapi/test_storage.cpp \
	coreapi/test_storagedisks.cpp \
	coreapi/test_shelltable.cpp \
	coreapi/test_daemons.cpp \
	coreapi/test_hbbtv.cpp \
	coreapi/test_update.cpp \
	coreapi/test_settingssource.cpp \
	coreapi/test_settings.cpp \
	coreapi/test_couple.cpp \
	coreapi/test_schema.cpp \
	coreapi/test_settingspairs.cpp \
	coreapi/test_settingschoices.cpp \
	coreapi/test_menuspec.cpp \
	coreapi/test_settingstable.cpp \
	coreapi/test_apply.cpp \
	coreapi/test_apply_audio.cpp \
	coreapi/test_apply_cec.cpp \
	coreapi/test_apply_record.cpp \
	coreapi/test_apply_hdd.cpp \
	coreapi/test_apply_webchannels.cpp \
	coreapi/test_webchannels.cpp \
	coreapi/test_applymisc.cpp \
	coreapi/test_applykeys.cpp \
	coreapi/test_applylang.cpp \
	coreapi/test_applyci.cpp \
	coreapi/test_applyservices.cpp \
	coreapi/test_applyupdate.cpp \
	coreapi/test_apply_panels.cpp \
	coreapi/test_apply_osd.cpp \
	gui/test_settingactive.cpp \
	gui/test_settingfollow.cpp \
	system/test_cutstring.cpp \
	gui/test_yaftreap.cpp \
	gui/test_ccpicturesize.cpp \
	gui/test_opkgdeps.cpp \
	gui/test_opkgfailure.cpp \
	gui/test_opkgcompanions.cpp \
	gui/test_opkgcategories.cpp \
	gui/test_opkgsystem.cpp \
	eitd/test_dvbstring.cpp \
	httpd/test_server.cpp \
	support/test_httpclient.cpp \
	coreapi/test_httpstatus.cpp \
	httpd/test_httpjson.cpp \
	eitd/test_xmltvtime.cpp \
	scriptapi/test_scriptcurl.cpp \
	httpd/test_router.cpp \
	httpd/test_toolflag.cpp \
	httpd/test_serverbridge.cpp \
	httpd/test_credentials.cpp \
	httpd/test_auth.cpp \
	httpd/test_netmatch.cpp \
	httpd/test_webconfig.cpp \
	httpd/test_static.cpp \
	httpd/test_apppaths.cpp \
	coreapi/test_sse.cpp \
	coreapi/test_endpoints_read.cpp \
	coreapi/test_endpoints_write.cpp \
	httpd/test_openapi.cpp \
	httpd/compat/test_compat_serializer.cpp \
	httpd/compat/test_compat_query.cpp \
	httpd/compat/test_compat_hook.cpp \
	httpd/compat/test_compat_mount.cpp \
	httpd/compat/test_compat_levels.cpp \
	httpd/compat/test_compat_usage.cpp \
	httpd/compat/test_compat_standby.cpp \
	httpd/compat/test_compat_settingsfile.cpp \
	coreapi/test_filebody.cpp \
	coreapi/test_requesthost.cpp \
	httpd/test_xmltv.cpp \
	coreapi/test_logos.cpp \
	coreapi/test_picturestart.cpp \
	coreapi/test_channelreload.cpp \
	coreapi/test_rawconfig.cpp \
	coreapi/test_infoicons.cpp \
	coreapi/test_streaming.cpp \
	httpd/test_webtv.cpp \
	httpd/test_byterange.cpp \
	$(MCP_TESTS) \
	$(UPNP_TESTS) \
	coreapi/test_browserplay.cpp \
	coreapi/test_browserstream.cpp \
	coreapi/test_storagefile.cpp \
	coreapi/test_storageroots.cpp \
	coreapi/test_settingsfields.cpp \
	coreapi/test_keyscolors.cpp \
	coreapi/test_settingselements.cpp \
	$(PYTHON_TESTS) \
	support/test_counts.cpp \
	support/shape.cpp \
	support/shape.h \
	support/httpclient.cpp \
	support/counts.cpp \
	support/answers.cpp \
	support/parts.cpp \
	support/parts.h \
	support/fetchserver.cpp \
	support/helperstubs.cpp

# The channel object is linked rather than reimplemented, so a change to its copy
# behaviour fails the suite. It is the only object of the channel stack that links
# on its own. Everything the archive holds is pulled except the four adapters that
# bind to the running box: channelsource_real.o, systemsource_real.o,
# tunersource_real.o and eventsink_real.o all need the whole application, and none
# of them is reached because nothing here calls the install function each defines.
# settingssource_real.o is the one adapter that is driven: it needs the program's
# settings struct and a table, both of which a case builds.
# recordtuner.o is what a recording decides about the live frontend, plain code
# over values read off the box, linked so the cases drive the object the
# program runs.
# audioplay.o is the thread of the audio player, with the two objects its files
# are described by, and netfile.o opens the stations it plays;
# test_audioplay.cpp answers for the decoders behind it.
# rcinput.o carries the message queue under test; abstime.o and stopsignal.o,
# which needs nothing but the C library, are the objects it needs besides the
# stubs in test_postmsg.cpp. commandsink_real.o comes out of the
# archive with it, which is why that adapter lives in a file of its own.
# tsaudiotype.o reads the audio type of a recording from its frames and needs
# nothing besides the C library.
# The timer daemon's client is linked for the same reason as the channel object:
# what a list read does with an answer that stops early is its own logic.
# httptool.o is the client the box talks to another box with, and the cases that
# pin what it puts on the wire answer it with a socket rather than reading the
# source: a header it stopped sending is only visible at the other end.
# remotetimer.o is what the timer screen asks another box's API with, driven the
# same way: what it sends, how it logs in when the other end refuses, and how it
# reads a list back are all visible only from the other side of a socket.
# timerwake.o is one object of the timer daemon that links on its own;
# timerepg.o, the moment a recording's guide event is looked up at, is the other.
# reap.o is how the terminal collects its own child, linked so the cases
# drive the object the program runs; it needs nothing but the C library.
# edvbstring.o is the conversion of DVB text to UTF-8, plain code over its own
# tables, linked likewise. Where the Freesat guide is built in, it calls the
# decoder in SIutils.o, which needs nothing but the C library either.
# cc_picture_size.o gives the size a picture component takes and needs
# nothing; it is linked alone, as the components around it are not.
# The picture loaders, bmp.o to svg.o, read a file and need nothing but the
# library of its format; for GIF that is the one configure finds.
# opkg_deps.o reads what opkg reports about dependencies it cannot satisfy and
# needs nothing but the C++ library; it is linked alone as well, without the
# package manager beside it. So is opkg_failure.o, which reads why opkg failed,
# opkg_companions.o, which tells what the package manager installs and removes
# along with a package, opkg_categories.o, which sorts its packages into
# categories and searches them, and opkg_system.o, which knows those a box can
# not do without.
# script_curl.o is the download the Lua and the Python binding both make. It
# reads the proxy out of the settings struct that test_postmsg.cpp defines.
# helpers.o carries the spawn helper the shipped program uses, so the case that
# pins what it does with an ampersand drives that object and not a copy. debug.o,
# the json archive and the network library are what it needs besides;
# helperstubs.cpp answers for the screen it also draws on.
# The server archive is listed ahead of the layer under it, because a static
# archive only answers symbols asked for by something already on the line.
# The settings file reader is named because the server archive reads its own
# configuration through the one the rest of the tree uses, and that library is
# built beside it rather than found on the system.
# The crypto library is named here rather than left to the environment: this suite
# is linked by hand, so the derivation and the constant time comparison would
# otherwise be undefined symbols at the end of the line. The TLS library beside
# it answers for the encrypted stations test_audioplay.cpp sets up.
# The xml library is named because the compatibility layer escapes a value with
# the tree's own converter, and that converter shares an object with the parser.
# fbc.o is how the slots of an FBC tuner are read from and written to the
# driver's files, and nothing else, so the cases drive it against a tree of
# their own.
# The zapit client archive is what getPIDS lives in, so the case that pins what it
# does with a daemon that answers short drives that code and not a copy; it needs
# the connection library after it.
# The network library answers the address an interface choice shows and the
# host name and default route helpers.o reads.
# libutil answers the pseudo terminal helpers.o opens, and libdl answers
# dlsym(), by which cases reach the real fork(), open() and fchmod() behind
# their stand-ins; glibc before 2.34 keeps both outside libc.
# The UPnP client parses its answers with the XML tree library, so it comes
# before that.
coreapi_tests_LDADD = \
	$(top_builddir)/src/httpd/libhttpd.a \
	$(top_builddir)/src/coreapi/libcoreapi.a \
	$(UPNP_LIBS) \
	$(PYTHON_TEST_LIBS) \
	$(top_builddir)/lib/xmltree/libxmltree.a \
	$(top_builddir)/src/system/helpers.o \
	$(top_builddir)/src/system/httptool.o \
	$(top_builddir)/src/system/remotetimer.o \
	$(top_builddir)/src/system/recordname.o \
	$(top_builddir)/src/system/m3u.o \
	$(top_builddir)/src/gui/widget/yaft/reap.o \
	$(top_builddir)/src/gui/components/cc_picture_size.o \
	$(top_builddir)/src/gui/opkg/opkg_deps.o \
	$(top_builddir)/src/gui/opkg/opkg_failure.o \
	$(top_builddir)/src/gui/opkg/opkg_companions.o \
	$(top_builddir)/src/gui/opkg/opkg_categories.o \
	$(top_builddir)/src/gui/opkg/opkg_system.o \
	$(top_builddir)/src/eitd/edvbstring.o \
	$(top_builddir)/src/eitd/SIutils.o \
	$(top_builddir)/src/eitd/xmltvtime.o \
	$(top_builddir)/src/scriptapi/script_curl.o \
	$(top_builddir)/src/timerd/timerwake.o \
	$(top_builddir)/src/timerd/timerclock.o \
	$(top_builddir)/src/timerd/timerepg.o \
	$(top_builddir)/src/system/debug.o \
	$(top_builddir)/lib/jsoncpp/libjsoncpp.a \
	$(top_builddir)/src/zapit/channel.o \
	$(top_builddir)/src/zapit/fbc.o \
	$(top_builddir)/src/zapit/livetp.o \
	$(top_builddir)/src/zapit/ca_pids.o \
	$(top_builddir)/src/zapit/client/libzapitclient.a \
	$(top_builddir)/src/driver/audioplay.o \
	$(top_builddir)/src/driver/pinrules.o \
	$(top_builddir)/src/driver/audiofile.o \
	$(top_builddir)/src/driver/audiometadata.o \
	$(top_builddir)/src/driver/netfile.o \
	$(top_builddir)/src/driver/rcinput.o \
	$(top_builddir)/src/driver/abstime.o \
	$(top_builddir)/src/driver/tsaudiotype.o \
	$(top_builddir)/src/system/stopsignal.o \
	$(top_builddir)/src/driver/recordtuner.o \
	$(top_builddir)/src/driver/pictureviewer/bmp.o \
	$(top_builddir)/src/driver/pictureviewer/crw.o \
	$(top_builddir)/src/driver/pictureviewer/gif.o \
	$(top_builddir)/src/driver/pictureviewer/jpeg.o \
	$(top_builddir)/src/driver/pictureviewer/png.o \
	$(top_builddir)/src/driver/pictureviewer/svg.o \
	$(top_builddir)/lib/libmd5sum/libmd5sum.a \
	$(top_builddir)/lib/libconfigfile/libconfigfile.a \
	$(top_builddir)/lib/timerdclient/libtimerdclient.a \
	$(top_builddir)/lib/libnet/libnet.a \
	$(top_builddir)/lib/connection/libconnection.a \
	-lOpenThreads \
	-lcurl \
	@MHD_LIBS@ \
	$(PUGIXML_LIBS) \
	-lssl \
	-lcrypto \
	@PNG_LIBS@ \
	@TEST_GIF_LIBS@ \
	-ljpeg \
	-lz \
	-lutil \
	-ldl \
	-lpthread

# The cases mostly wait on timeouts rather than compute, so the suite runs as
# parts side by side under make -j, each a share of the source files. The last
# entry runs no case: it reads what every part recorded and judges the counts
# and answers as one run would, and refuses unless every case ran exactly once.
# How many parts is this list alone; add a name to have one more.
PART_TESTS = part-01.part part-02.part part-03.part part-04.part part-05.part part-06.part \
	part-07.part part-08.part part-09.part part-10.part part-11.part part-12.part
TESTS = $(PART_TESTS) whole.merge
TEST_EXTENSIONS = .part .merge

# Catch2 passes a case that ran no assertion at all unless it is asked to object,
# so a case whose only check sits behind a loop nobody enters reads as green. The
# harness hands over the name of the entry, which carries the part's number.
PART_LOG_COMPILER = $(SHELL) -c 'k=`expr "$$0" : ".*part-\([0-9]*\)\.part$$"`; rm -f part-$$k.state; set -- $(PART_TESTS); \
	exec ./coreapi_tests$(EXEEXT) -w NoAssertions --part "$$k/$$\#"'
MERGE_LOG_COMPILER = $(SHELL) -c 'set -- $(PART_TESTS); exec ./coreapi_tests$(EXEEXT) --merge "$$\#"'

# A part run by an earlier binary is run again rather than merged.
$(PART_TESTS:.part=.log) whole.log: coreapi_tests$(EXEEXT)
whole.log: $(PART_TESTS:.part=.log)

# Names for the harness to run, nothing more.
$(PART_TESTS) whole.merge:
	@: > $@

EXTRA_DIST = support/catch.hpp support/fakes.h support/fetchserver.h support/nofreefile.h support/phaseenv.h support/phasefakes.h support/phaseseams.inc support/fakevideo.h support/fakeaudio.h support/fakececlink.h scan/apply-phase-seams.txt support/conditions.h support/rcfixture.h support/counts.h support/answers.h support/counts.txt support/counts-mcp.txt support/part-seconds.txt support/httpclient.h support/fakemisc.h support/fakesectionsd.h support/fakerc.h support/fakelocalization.h support/applytest.h support/fakeci.h support/fakeservices.h support/fakeupdate.h support/fakeplugins.h support/fakeweather.h support/fakelcd4l.h support/fakevfd.h support/fakeglcd.h support/fakeosd.h support/boundedrows.h support/fakerecordconfig.h support/fakehdd.h support/fakewebchannels.h \
	scan/extract-enum.sh support/merge-counts.sh \
	scan/check-hook.sh scan/check-fieldtypes.sh \
	scan/check-hardware.sh scan/pastes.awk scan/fixtures/pastes scan/check-cecmodes.sh scan/check-denominator.sh \
	scan/check-sections.sh scan/check-color-defaults.sh scan/check-callback-boundary.sh scan/check-legacy-mount.sh \
	scan/check-legacy-levels.sh \
	scan/check-server-credentials.sh scan/check-legacy-bodygate.sh \
	scan/check-channellist-invalidation.sh \
	scan/check-lock-counts-rebuilt.sh \
	scan/check-webtv-age.sh \
	scan/check-lua-row-icon.sh \
	scan/check-lua-thread-integers.sh \
	scan/check-python-error-kept.sh \
	scan/check-python-parse-types.sh \
	scan/check-python-call-args.sh \
	scan/check-script-text-chars.sh \
	scan/check-lua-lookup-defaults.sh \
	scan/check-locale-work.sh \
	scan/check-button-label-defaults.sh \
	scan/check-timerd-response-zeroed.sh \
	scan/check-timerd-config-copies.sh \
	scan/check-erase-decrement.sh \
	scan/check-script-screenshot.sh \
	scan/check-listed-guides.sh \
	scan/check-timer-stop-saved.sh \
	scan/check-record-shutdown.sh \
	scan/check-timer-epgid.sh \
	scan/check-live-displaced.sh \
	scan/check-record-tuner.sh \
	scan/check-xmltv-auto-lock.sh \
	scan/check-parental-ui.sh \
	scan/check-version-answers.sh \
	scan/check-list-reader-threads.sh scan/block.awk \
	scan/check-bedit-leave.sh \
	scan/check-wire-arms-top-level.sh \
	scan/check-script-menu-params.sh \
	scan/check-channelsinit-hold.sh \
	scan/assigned-lists.awk \
	scan/check-web-channel-lists.sh \
	scan/check-timerd-receive-checked.sh \
	scan/check-bouquet-rename.sh scan/check-zapit-write-checked.sh \
	scan/check-opkg-menu-items.sh \
	scan/check-locale-catalog.sh \
	scan/check-locale-work.sh \
	scan/check-locale-hint-breaks.sh scan/fixtures/locale-hint-breaks.locale \
	scan/check-python-module-surface.sh scan/fixtures/python-import-unknown.py \
	scan/fixtures/python-import-unknown-bracketed.py \
	scan/check-bouquet-save-atomic.sh \
	support/nothreads.h \
	scan/check-access-store.sh \
	scan/check-mute-source.sh \
	scan/check-channel-content-lock.sh \
	scan/check-bouquet-vector-lock.sh \
	scan/check-list-reader-lock.sh \
	scan/check-settings-text-lock.sh \
	scan/check-settings-list-lock.sh scan/fixtures/unguarded-list.cpp scan/fixtures/guarded-list.cpp scan/fixtures/unguarded-glcd.cpp scan/fixtures/unguarded-read.cpp \
	scan/check-standby-display.sh \
	scan/check-standby-abort.sh \
	scan/check-standby-wake.sh \
	scan/check-zap-standby.sh \
	scan/check-timeshift-start.sh \
	scan/check-timerlist-event.sh \
	scan/check-settings-replaced.sh scan/fixtures/replaced-reload.cpp scan/fixtures/unreplaced-reload.cpp \
	scan/check-loader-box-default.sh scan/fixtures/loader-row-default.cpp scan/fixtures/loader-literal-default.cpp \
	scan/fixtures/loader-late-source.cpp \
	scan/check-personalize-batch.sh scan/fixtures/personalize-lists-direct.cpp \
	scan/check-menu-busy.sh scan/fixtures/unbusy-menu-exec.cpp scan/fixtures/busy-menu-exec.cpp \
	scan/fixtures/unbusy-menu-exec-oneline.cpp scan/fixtures/busy-menu-exec-oneline.cpp \
	scan/fixtures/unbusy-menu-exec-dot.cpp scan/fixtures/unbusy-menu-exec-bare.cpp \
	scan/fixtures/unbusy-menu-exec-space.cpp \
	scan/check-pip-lock.sh \
	scan/check-signal-share.sh \
	scan/check-stop-signal.sh \
	scan/check-start-messages.sh \
	scan/check-timerd-clock.sh \
	scan/strip-comments.awk scan/blank-if0.awk scan/bounds.awk scan/pairs.awk scan/fields.awk \
	scan/keyvals.awk scan/choices.awk scan/enums.awk scan/labels.awk \
	scan/settingstext.awk scan/addsetting.awk scan/rows.awk scan/fixtures/addsetting.cpp scan/fixtures/addsetting-array.cpp scan/fixtures/display/display.cpp \
	scan/fixtures/arms/settingstable_arms.cpp scan/fixtures/arms/Makefile.am scan/fixtures/arms/site-in-arm.cpp \
	scan/fixtures/arms/site-bare.cpp scan/fixtures/arms/site-negated.cpp scan/fixtures/arms/site-dead.cpp \
	scan/fixtures/arms/site-built-under.cpp scan/fixtures/arms/site-built-other.cpp \
	scan/fixtures/arms/site-else3.cpp scan/fixtures/arms/site-and3.cpp scan/fixtures/arms/site-notand3.cpp \
	scan/fixtures/arms/site-elifelse.cpp scan/fixtures/arms/site-orand.cpp scan/fixtures/arms/site-bare2.cpp \
	scan/fixtures/arms/site-amtwice.cpp scan/fixtures/arms/site-amtwo.cpp \
	scan/fixtures/arms/site-continued.cpp scan/fixtures/arms/site-spans.cpp scan/fixtures/fixed-text.cpp scan/fixtures/bogus-key.cpp scan/fixtures/bogus-key-four.cpp scan/fixtures/bogus-key-macro.cpp scan/fixtures/bogus-unit.cpp scan/fixtures/unread-wrapped.cpp scan/fixtures/unread-combined.cpp \
	scan/fixtures/alternatives/settingstable_alternatives.cpp \
	scan/extract-pairs.sh scan/extract-elements.sh scan/loadvalues.awk scan/extract-bounds.sh scan/extract-defines.sh \
	scan/extract-choices.sh scan/extract-constants.sh scan/extract-labels.sh \
	scan/extract-groups.sh scan/groups.awk \
	scan/extract-httpcodes.sh \
	scan/check-setting-wiring.sh scan/fixtures/wiring scan/check-apply-groups.sh scan/applyrows.awk scan/applyreads.awk scan/applygroups.awk scan/applyregs.awk scan/apply-eval-needs.txt \
	scan/wiringapply.awk scan/wiringrows.awk scan/fixtures/apply \
	scan/check-narrowing.sh support/narrow-probe.cpp

# What the program says about its own settings, read out of its source so a
# declared row can be held to it. Built before anything else here.
#
# Rebuilt every time and never from a stamp: a table read against yesterday's
# extraction is a check on nothing in particular, and the extraction costs a
# second. Each script refuses to print a short answer, so a regex that stopped
# matching stops the build here rather than leaving the cases comparing nothing.
# The generated table of key names is read by a case here for the same reason the
# layer under test reads it. A file that has never been written is not one the
# recorded dependencies can bring into being, so it is asked for rather than left
# to the order the directories are built in.
BUILT_SOURCES = $(top_builddir)/src/tools/rcsim.h openapi.json settings-pairs.txt settings-pairs-built.txt settings-load-values.inc settings-elements.txt settings-element-names.inc settings-keys.txt settings-bounds.txt settings-locales.txt \
	settings-choices.txt settings-labels.txt settings-groups.txt errorcodes.txt statuses.txt httpcodes.txt
CLEANFILES = openapi.json settings-pairs.txt settings-pairs-built.txt settings-load-values.inc settings-elements.txt settings-element-names.inc settings-keys.txt settings-bounds.txt settings-locales.txt \
	settings-choices.txt settings-labels.txt settings-groups.txt errorcodes.txt statuses.txt httpcodes.txt \
	counts.actual answers.actual \
	$(PART_TESTS) whole.merge part-*.state part-*.state.tmp part-seconds.actual

# The members each of the two enums declares, so that a walk of one in the suite
# is answerable to the header it came from. The error codes are walked from a
# list written out by hand and this is what holds that list to the header; the
# statuses are walked from this file itself, so adding one moves a number here
# rather than leaving the last of them outside a hand written bound.
errorcodes.txt: FORCE
	@$(SHELL) $(srcdir)/scan/extract-enum.sh $(top_srcdir) src/coreapi/base/errors.h ErrorCode 60 > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

statuses.txt: FORCE
	@$(SHELL) $(srcdir)/scan/extract-enum.sh $(top_srcdir) src/coreapi/base/result.h Status 6 > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

# The codes the server has names for, so that the pair which turns one into a
# domain status and back is walked rather than transcribed. The floor is under
# what the header holds today and above what a scan that stopped matching would
# print.
httpcodes.txt: FORCE
	@$(SHELL) $(srcdir)/scan/extract-httpcodes.sh $(top_srcdir)/src/httpd/http.h 12 > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

settings-pairs.txt: FORCE
	@$(SHELL) $(srcdir)/scan/extract-pairs.sh $(top_srcdir)/src/neutrino.cpp $(top_srcdir)/src > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

settings-pairs-built.txt: FORCE
	@CXXCPP="$(CXX) -E" $(SHELL) $(srcdir)/scan/extract-pairs.sh -b $(top_srcdir)/src/neutrino.cpp $(top_srcdir)/src $(top_builddir)/config.h > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

# The same pairs with the names the load falls back to written as the numbers
# the compiler gives them.
settings-load-values.inc: settings-pairs-built.txt
	@awk -f $(srcdir)/scan/loadvalues.awk settings-pairs-built.txt > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

# The key and the default of each element of an array, which the load builds rather
# than writes out. Needs the names of the locales to say what a table of timeouts is
# called, so it waits for that file.
settings-elements.txt: settings-locales.txt FORCE
	@$(SHELL) $(srcdir)/scan/extract-elements.sh $(top_srcdir)/src/neutrino.cpp $(top_srcdir)/src settings-locales.txt > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

# The enumerators the tables of elements are written in the order of, named so that
# the compiler gives each its number, as the load values above are. An enumerator that
# only some builds have is left out of the others.
settings-element-names.inc: settings-elements.txt
	@awk -F'\t' '$$1 == "T" { if ($$7 != "-") printf "#if %s\n", $$7; printf "\t{ \"%s\", \"%s\", (long) SNeutrinoSettings::%s },\n", $$2, $$3, $$3; if ($$7 != "-") print "#endif" }' settings-elements.txt > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

settings-keys.txt: FORCE
	@$(SHELL) $(srcdir)/scan/extract-pairs.sh -k $(top_srcdir)/src > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

settings-bounds.txt: FORCE
	@$(SHELL) $(srcdir)/scan/extract-bounds.sh $(top_srcdir)/src > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

settings-locales.txt: FORCE
	@$(SHELL) $(srcdir)/scan/extract-bounds.sh -l $(top_srcdir)/src > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

# The hardware libraries are read beside the tree's own source, because a screen
# states a choice under a name one of them declares.
settings-choices.txt: FORCE
	@$(SHELL) $(srcdir)/scan/extract-choices.sh $(top_srcdir)/src $(top_srcdir)/lib $(STB_HAL_CST) > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

# The label the screens state beside a setting they offer as neither a range nor
# a table of choices, which is what the two scans above cannot reach.
settings-labels.txt: FORCE
	@$(SHELL) $(srcdir)/scan/extract-labels.sh $(top_srcdir)/src > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

# The heading each screen files a setting under and the order the screens lead to the
# headings, which the heading a row names and the order of a section's headings are held to.
settings-groups.txt: FORCE
	@$(SHELL) $(srcdir)/scan/extract-groups.sh $(top_srcdir)/src > $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

# The document the server answers with, written out by the target that owns it
# and read here so that the two are held to being the same bytes. Made through
# that target rather than copied from wherever it was last left, because the
# file is what a client's types come out of and one built before the change
# under test would be compared against nothing in particular. Making it there
# also rebuilds the archive it is written out of, which building this directory
# on its own does not.
$(top_builddir)/src/tools/rcsim.h:
	@$(MAKE) $(AM_MAKEFLAGS) -C $(top_builddir)/src/tools rcsim.h >/dev/null

openapi.json: FORCE
	@$(MAKE) $(AM_MAKEFLAGS) -C $(top_builddir)/src/httpd openapi.json >/dev/null
	@cp -f $(top_builddir)/src/httpd/openapi.json $@.tmp && mv -f $@.tmp $@ || { rm -f $@.tmp $@; exit 1; }

# The program's objects among the cases' inputs are made by the directory
# that builds the program, with the program's flags. Left to make's built-in
# rule, one whose source changed would be compiled here, with the flags of the
# cases and their include paths, and the program would link that object too.
# The source as a prerequisite keeps the rule to objects that have one, so
# make finds no way through it to an archive.
$(top_builddir)/src/%.o: $(top_srcdir)/src/%.cpp FORCE
	@$(MAKE) $(AM_MAKEFLAGS) -C $(@D) $(@F)
$(top_builddir)/src/%.o: $(top_srcdir)/src/%.c FORCE
	@$(MAKE) $(AM_MAKEFLAGS) -C $(@D) $(@F)

FORCE:
.PHONY: FORCE

# check-narrowing.sh is shipped beside these and is deliberately not run here.
# It drives the two guards in the router that compare a value with itself
# narrowed to a long, and where a long is eight bytes the compiler removes them:
# a run on this host would report a pass about code that is not in the binary,
# so the script refuses to run there. It is run by hand in the image this
# project keeps for the oldest compiler it supports, which is also the only
# environment here with the target's four byte long, and its header says how.

# Named as a prerequisite rather than left beside check-TESTS: automake asks for the
# two of them in one make, which under -j runs them at the same time, and these scans
# start compilers and write files while the cases are running. What that cost the
# suite was cases that read the clock or the free space going red on a loaded machine
# and green on a quiet one. Ordered here rather than in check-am, because check-am is
# automake's and this is not.
#
# Each scan reads the tree and nothing the others write, so they run beside
# each other under make -j; only the cases are kept apart from them.
SCAN_CHECKS = \
	scan-sources \
	scan-wiring-fixtures \
	scan-hook \
	scan-legacy-mount \
	scan-legacy-levels \
	scan-server-credentials \
	scan-legacy-bodygate \
	scan-fieldtypes \
	scan-hardware \
	scan-cecmodes \
	scan-denominator \
	scan-apply-groups \
	scan-apply-groups-fixtures \
	scan-sections \
	scan-color-defaults \
	scan-locale-catalog \
	scan-addsetting \
	scan-addsetting-arms \
	scan-label-display \
	scan-row-alternatives \
	scan-locale-fixed-text \
	scan-callback-boundary \
	scan-channellist-invalidation \
	scan-lock-counts-rebuilt \
	scan-webtv-age \
	scan-locale-hint-breaks \
	scan-lua-row-icon \
	scan-lua-thread-integers \
	scan-python-error-kept \
	scan-python-parse-types \
	scan-python-call-args \
	scan-script-text-chars \
	scan-lua-lookup-defaults \
	scan-locale-work \
	scan-button-label-defaults \
	scan-timerd-response-zeroed \
	scan-timerd-config-copies \
	scan-erase-decrement \
	scan-script-screenshot \
	scan-listed-guides \
	scan-timer-stop-saved \
	scan-record-shutdown \
	scan-timer-epgid \
	scan-live-displaced \
	scan-record-tuner \
	scan-xmltv-auto-lock \
	scan-parental-ui \
	scan-version-answers \
	scan-list-reader-threads \
	scan-bedit-leave \
	scan-wire-arms-top-level \
	scan-script-menu-params \
	scan-channelsinit-hold \
	scan-web-channel-lists \
	scan-timerd-receive-checked \
	scan-bouquet-rename \
	scan-zapit-write-checked \
	scan-opkg-menu-items \
	scan-bouquet-save-atomic \
	scan-access-store \
	scan-mute-source \
	scan-channel-content-lock \
	scan-bouquet-vector-lock \
	scan-list-reader-lock \
	scan-settings-text-lock \
	scan-settings-list-lock \
	scan-standby-display \
	scan-standby-abort \
	scan-standby-wake \
	scan-zap-standby \
	scan-timeshift-start \
	scan-timerlist-event \
	scan-menu-busy \
	scan-settings-replaced \
	scan-loader-box-default \
	scan-personalize-batch \
	scan-python-module-surface

check-local: $(SCAN_CHECKS)
$(SCAN_CHECKS): check-TESTS
.PHONY: $(SCAN_CHECKS)

# A test file no source list mentions is compiled by nothing and would pass unnoticed.
scan-sources:
	@stray=`cd $(srcdir) && find httpd/mcp httpd/oauth -name 'test_*.cpp' 2>/dev/null | sort | while read f; do \
		case " $(MCP_TEST_SOURCES) " in *" $$f "*) ;; *) echo $$f;; esac; done`; \
	test -z "$$stray" || { echo "not in MCP_TEST_SOURCES: $$stray" >&2; exit 1; }
	@orphan=`cd $(srcdir) && find . -name 'test_*.cpp' | sed 's|^\./||' | sort | while read f; do \
		case " $(coreapi_tests_SOURCES) $(MCP_TEST_SOURCES) $(UPNP_TEST_SOURCES) $(PYTHON_TEST_SOURCES) " in *" $$f "*) ;; *) echo $$f;; esac; done`; \
	test -z "$$orphan" || { echo "not in coreapi_tests_SOURCES: $$orphan" >&2; exit 1; }

scan-hook:
	@$(SHELL) $(srcdir)/scan/check-hook.sh $(top_srcdir)/src/neutrino.cpp

scan-legacy-mount:
	@$(SHELL) $(srcdir)/scan/check-legacy-mount.sh $(top_srcdir)/src/neutrino.cpp

scan-legacy-levels:
	@$(SHELL) $(srcdir)/scan/check-legacy-levels.sh $(top_srcdir)/src/httpd/compat/controlapi.cpp $(top_srcdir)/src/httpd/compat/levels.cpp

scan-server-credentials:
	@$(SHELL) $(srcdir)/scan/check-server-credentials.sh $(top_srcdir)/src/httpd/server.cpp

scan-legacy-bodygate:
	@$(SHELL) $(srcdir)/scan/check-legacy-bodygate.sh $(top_srcdir)/src/httpd/server.cpp

scan-fieldtypes:
	@$(SHELL) $(srcdir)/scan/check-fieldtypes.sh "$(CXX)" $(DEFS) $(AM_CPPFLAGS) $(AM_CXXFLAGS) -I$(top_srcdir)/src/coreapi

# A table may name a constant of the hardware library, and the coolstream
# library is not the one this build was configured with, so its headers are
# named here for the compilations that define its hardware. The script puts them
# first there and nowhere else: some carry names libstb-hal has too. The scan
# asks only whether a row compiles, so one of the two series stands for both
# (libstb-hal's headers take hd2 without BOXMODEL_CST_HD1).
scan-hardware:
	@CST_CPPFLAGS="-I$(STB_HAL_CST)/hd2" \
		$(SHELL) $(srcdir)/scan/check-hardware.sh "$(CXX)" $(top_builddir)/config.h $(top_srcdir)/src/coreapi/settings \
		$(DEFS) $(AM_CPPFLAGS) $(AM_CXXFLAGS) -I$(top_srcdir)/src/coreapi
	@test -z "`awk -f $(srcdir)/scan/pastes.awk $(srcdir)/scan/fixtures/pastes/cannot.h`" \
		|| { echo "pastes.awk names a paste that cannot spell a build condition" >&2; exit 1; }
	@for d in PASTE_PREFIX PASTE_SUFFIX PASTE_BOTH PASTE_SPLIT PASTE_QUOTED; do \
		sed -n "/define $$d/{p;/\\\\$$/{n;p;}}" $(srcdir)/scan/fixtures/pastes/spells.h > pastes-one.h; \
		test "`awk -f $(srcdir)/scan/pastes.awk pastes-one.h`" = pastes-one.h \
			|| { echo "pastes.awk passes $$d, which can spell a build condition" >&2; rm -f pastes-one.h; exit 1; }; \
	done; rm -f pastes-one.h

scan-cecmodes:
	@$(SHELL) $(srcdir)/scan/check-cecmodes.sh $(top_srcdir)

scan-denominator:
	@$(SHELL) $(srcdir)/scan/check-denominator.sh $(top_srcdir)

# The tree is held to its groups, and then the scan is shown to go red. Each directory
# under fixtures/apply is a small tree of its own, with the answer the scan must give
# in its expect file: pass, or fail with the sentence it fails with and the key it
# names. A fixture that fails for another reason than the one written is no proof
# that the scan sees the case.
scan-apply-groups:
	@$(SHELL) $(srcdir)/scan/check-apply-groups.sh $(top_srcdir)

scan-apply-groups-fixtures:
	@for d in $(srcdir)/scan/fixtures/apply/*/; do \
		want=`sed -n 1p $$d/expect`; phrase=`sed -n 2p $$d/expect`; key=`sed -n 3p $$d/expect`; \
		err=`APPLY_FLOOR_KEYS=0 APPLY_FLOOR_READS=0 APPLY_FLOOR_APPLY=0 APPLY_EVAL_OPTIONAL=1 $(SHELL) $(srcdir)/scan/check-apply-groups.sh $$d $$d/apply-eval-needs.txt 2>&1 >/dev/null` && got=pass || got=fail; \
		test "$$got" = "$$want" || { echo "check-apply-groups.sh answers $$got over $$d, expected $$want" >&2; echo "$$err" >&2; exit 1; }; \
		test "$$want" = pass && continue; \
		case "$$err" in *"$$phrase"*"$$key"*|*"$$key"*"$$phrase"*) ;; *) \
			echo "check-apply-groups.sh fails over $$d for another reason than '$$phrase' of $$key:" >&2; echo "$$err" >&2; exit 1;; esac; \
	done

scan-sections:
	@$(SHELL) $(srcdir)/scan/check-sections.sh $(top_srcdir)

scan-color-defaults:
	@$(SHELL) $(srcdir)/scan/check-color-defaults.sh $(top_srcdir)

scan-locale-catalog:
	@$(SHELL) $(srcdir)/scan/check-locale-catalog.sh $(top_srcdir)

# A call that builds an item from the declaration is a row the extractors mark
# DERIVED. The fixture is read through the same scan as the tree, and the grep
# names the fixture's key, so exactly one is what shows the scan recognises the call.
# Pairs and the key list are not here: they read neutrino.cpp, not a screen.
scan-addsetting:
	@for x in choices bounds labels; do \
		all=`SCAN_EXTRA=$(srcdir)/scan/fixtures $(SHELL) $(srcdir)/scan/extract-$$x.sh $(top_srcdir)/src $(top_srcdir)/lib` \
			|| { echo "extract-$$x.sh failed" >&2; exit 1; }; \
		out=`printf '%s\n' "$$all" | grep -c '^scan_addsetting_fixture[[:space:]].*DERIVED'`; \
		test "$$out" = 1 || { echo "extract-$$x.sh does not read an addSetting site as derived" >&2; exit 1; }; \
		out=`printf '%s\n' "$$all" | grep -c '^scan_addsetting\.dotted_fixture[[:space:]].*DERIVED'`; \
		test "$$out" = 1 || { echo "extract-$$x.sh does not read an addSetting site with a dotted key as derived" >&2; exit 1; }; \
		for k in choice number; do \
			out=`printf '%s\n' "$$all" | grep -c "^scan_addsetting_$${k}_fixture[[:space:]].*DERIVED"`; \
			test "$$out" = 1 || { echo "extract-$$x.sh does not read a typed $$k site as derived" >&2; exit 1; }; \
		done; \
		for k in first second armed last; do \
			out=`printf '%s\n' "$$all" | grep -c "^scan_array_$$k[[:space:]].*DERIVED"`; \
			test "$$out" = 1 || { echo "extract-$$x.sh does not read the element $$k of a key array as derived" >&2; exit 1; }; \
		done; \
		out=`printf '%s\n' "$$all" | grep -c '^kUnknownKeys'`; \
		test "$$out" = 0 || { echo "extract-$$x.sh reads a call on an array it cannot see as a site" >&2; exit 1; }; \
	done

# The one-off wiring check, held to what it must take as no change and what it must
# not: a typed builder and dropped defaults, an observer dropped for a grouped key and
# a hand-built chooser that only changed its observer are clean; a changed pulldown
# and an observer dropped where no group runs stay mismatches.
scan-wiring-fixtures:
	@d=$(srcdir)/scan/fixtures/wiring; run() { WIRING_OLD=$$d/screen-old.cpp WIRING_TOP=$(top_srcdir) WIRING_GROUPS=$$d/apply_fixture.cpp \
		$(SHELL) $(srcdir)/scan/check-setting-wiring.sh old $$d/$$1-new.cpp 2>&1; }; \
	out=`run screen` && ! printf '%s\n' "$$out" | grep -q MISMATCH \
		|| { echo "check-setting-wiring.sh finds a mismatch in a conversion that changes nothing:" >&2; printf '%s\n' "$$out" >&2; exit 1; }; \
	out=`run pulldown`; printf '%s\n' "$$out" | grep -q 'MISMATCH .*scan_wiring_typed' \
		|| { echo "check-setting-wiring.sh passes a changed pulldown" >&2; exit 1; }; \
	out=`run ungrouped`; printf '%s\n' "$$out" | grep -q 'MISMATCH .*scan_wiring_plain' \
		|| { echo "check-setting-wiring.sh passes an observer dropped where no group runs" >&2; exit 1; }

# A key whose row a build leaves out may be passed over only where the site goes
# with it. Each fixture file is one shape, and each must come out as written here.
scan-addsetting-arms:
	@out=`SCAN_EXTRA=$(srcdir)/scan/fixtures/arms $(SHELL) $(srcdir)/scan/extract-choices.sh $(top_srcdir)/src $(top_srcdir)/lib \
		| awk -F'\t' '$$4 == "DERIVED" && $$3 ~ /fixtures\/arms\// { f = $$3; sub(/^.*\//, "", f); sub(/:.*$$/, "", f); print f "=" $$5 }' \
		| LC_ALL=C sort | tr '\n' '|'`; \
	row='row defined(SCAN_ARMS_OPTION)'; arm='arm defined(SCAN_ARMS_OPTION)'; \
	want="site-amtwice.cpp=$$row|site-amtwo.cpp=$$row|site-and3.cpp=$$arm|site-bare.cpp=$$row|site-bare2.cpp=$$row|site-built-other.cpp=$$row|site-built-under.cpp=$$arm|site-continued.cpp=$$row|site-dead.cpp=?|site-elifelse.cpp=$$row|site-else3.cpp=$$row|site-in-arm.cpp=$$arm|site-negated.cpp=$$row|site-notand3.cpp=$$row|site-orand.cpp=$$row|site-spans.cpp=$$row|"; \
	test "$$out" = "$$want" || { echo "extract-choices.sh reads the arms of a derived site wrong:" >&2; echo "  got  $$out" >&2; echo "  want $$want" >&2; exit 1; }

# A forwarder that is never active only shows a value, and the label it shows it under
# is no statement about the setting's label. One that can be activated is read.
scan-label-display:
	@all=`SCAN_EXTRA=$(srcdir)/scan/fixtures/display $(SHELL) $(srcdir)/scan/extract-labels.sh $(top_srcdir)/src $(top_srcdir)/lib`; \
	out=`printf '%s\n' "$$all" | grep -c '^scan_display_shown[[:space:]]'`; \
	test "$$out" = 0 || { echo "extract-labels.sh reads a display that is never active as a stated label" >&2; exit 1; }; \
	out=`printf '%s\n' "$$all" | grep -c '^scan_display_edited[[:space:]]'`; \
	test "$$out" = 1 || { echo "extract-labels.sh does not read a forwarder that can be activated" >&2; exit 1; }

# The arms of one #if chain in a row's list are one position, and every value an
# arm offers there is read. A number's list names a value in words and offers no
# entry.
scan-row-alternatives:
	@out=`awk -v keepstrings=1 -f $(srcdir)/scan/strip-comments.awk $(srcdir)/scan/fixtures/alternatives/settingstable_alternatives.cpp \
		| awk -f $(srcdir)/scan/blank-if0.awk | awk -f $(srcdir)/scan/rows.awk | tr '\t\n' ':|'`; \
	want='E:kScanAlternatives:0|E:kScanAlternatives:5|E:kScanAlternatives:3|E:kScanAlternatives:1|E:kScanAlternatives:2|E:kScanNamedNumber:0|R:scan_alternatives:Enum:kScanAlternatives:-|R:scan_named_number:Int:-:-|'; \
	test "$$out" = "$$want" || { echo "rows.awk reads a row's list wrong:" >&2; echo "  got  $$out" >&2; echo "  want $$want" >&2; exit 1; }

# An entry's fixed text is no catalog name, and a mistyped key still is a failure.
scan-locale-fixed-text:
	@CATALOG_CHECK_EXTRA=$(srcdir)/scan/fixtures/fixed-text.cpp $(SHELL) $(srcdir)/scan/check-locale-catalog.sh $(top_srcdir) >/dev/null \
		|| { echo "check-locale-catalog.sh reads an entry's fixed text as a catalog key" >&2; exit 1; }
	@for f in bogus-key bogus-key-four bogus-key-macro bogus-unit; do \
		err=`CATALOG_CHECK_EXTRA=$(srcdir)/scan/fixtures/$$f.cpp $(SHELL) $(srcdir)/scan/check-locale-catalog.sh $(top_srcdir) 2>&1 >/dev/null`; \
		case "$$err" in *no.such.catalog.key*) ;; *) echo "check-locale-catalog.sh passes a key the catalog does not carry ($$f)" >&2; exit 1;; esac; \
	done
	@for f in unread-wrapped unread-combined; do \
		err=`CATALOG_CHECK_EXTRA=$(srcdir)/scan/fixtures/$$f.cpp $(SHELL) $(srcdir)/scan/check-locale-catalog.sh $(top_srcdir) 2>&1 >/dev/null`; \
		case "$$err" in *"does not read"*) ;; *) echo "check-locale-catalog.sh lets a call it cannot read pass ($$f)" >&2; exit 1;; esac; \
	done

scan-callback-boundary:
	@$(SHELL) $(srcdir)/scan/check-callback-boundary.sh $(top_srcdir)/src/httpd

scan-channellist-invalidation:
	@$(SHELL) $(srcdir)/scan/check-channellist-invalidation.sh $(top_srcdir)

scan-lock-counts-rebuilt:
	@$(SHELL) $(srcdir)/scan/check-lock-counts-rebuilt.sh $(top_srcdir)

scan-webtv-age:
	@$(SHELL) $(srcdir)/scan/check-webtv-age.sh $(top_srcdir)

# Every menu hint ends its sentence before a line break; the fixture holds
# the cases the scan must name and the ones it must pass.
scan-locale-hint-breaks:
	@$(SHELL) $(srcdir)/scan/check-locale-hint-breaks.sh $(top_srcdir)
	@fx=$(srcdir)/scan/fixtures/locale-hint-breaks.locale; want=`grep -c '^menu\.hint_bad_' $$fx`; rc=0; \
	out=`$(SHELL) $(srcdir)/scan/check-locale-hint-breaks.sh $(top_srcdir) $$fx 2>/dev/null` || rc=$$?; \
	got=`printf '%s\n' "$$out" | grep -c ': menu\.hint_bad_'`; \
	other=`printf '%s\n' "$$out" | grep -c -e ': menu\.hint_good_' -e ': other\.'`; \
	[ $$rc = 1 ] && [ "$$got" = "$$want" ] && [ "$$other" = 0 ] || { \
		echo "check-locale-hint-breaks.sh names $$got of the $$want menu.hint_bad_ lines and $$other others in locale-hint-breaks.locale and ends with $$rc; all of them, no other and 1 are due" >&2; exit 1; }

scan-lua-row-icon:
	@$(SHELL) $(srcdir)/scan/check-pip-lock.sh $(top_srcdir)
	@$(SHELL) $(srcdir)/scan/check-lua-row-icon.sh $(top_srcdir)

scan-lua-thread-integers:
	@$(SHELL) $(srcdir)/scan/check-lua-thread-integers.sh $(top_srcdir)

scan-python-error-kept:
	@$(SHELL) $(srcdir)/scan/check-python-error-kept.sh $(top_srcdir)

scan-python-parse-types:
	@$(SHELL) $(srcdir)/scan/check-python-parse-types.sh $(top_srcdir)

scan-python-call-args:
	@$(SHELL) $(srcdir)/scan/check-python-call-args.sh $(top_srcdir)

scan-script-text-chars:
	@$(SHELL) $(srcdir)/scan/check-script-text-chars.sh $(top_srcdir)

scan-lua-lookup-defaults:
	@$(SHELL) $(srcdir)/scan/check-lua-lookup-defaults.sh $(top_srcdir)

scan-locale-work:
	@$(SHELL) $(srcdir)/scan/check-locale-work.sh $(top_srcdir)

scan-button-label-defaults:
	@$(SHELL) $(srcdir)/scan/check-signal-share.sh $(top_srcdir)
	@$(SHELL) $(srcdir)/scan/check-stop-signal.sh $(top_srcdir)
	@$(SHELL) $(srcdir)/scan/check-start-messages.sh $(top_srcdir)
	@$(SHELL) $(srcdir)/scan/check-timerd-clock.sh $(top_srcdir)
	@$(SHELL) $(srcdir)/scan/check-button-label-defaults.sh $(top_srcdir)

scan-timerd-response-zeroed:
	@$(SHELL) $(srcdir)/scan/check-timerd-response-zeroed.sh $(top_srcdir)

scan-timerd-config-copies:
	@$(SHELL) $(srcdir)/scan/check-timerd-config-copies.sh $(top_srcdir)

scan-erase-decrement:
	@$(SHELL) $(srcdir)/scan/check-erase-decrement.sh $(top_srcdir)

scan-script-screenshot:
	@$(SHELL) $(srcdir)/scan/check-script-screenshot.sh $(top_srcdir)

scan-listed-guides:
	@$(SHELL) $(srcdir)/scan/check-listed-guides.sh $(top_srcdir)

scan-timer-stop-saved:
	@$(SHELL) $(srcdir)/scan/check-timer-stop-saved.sh $(top_srcdir)

scan-record-shutdown:
	@$(SHELL) $(srcdir)/scan/check-record-shutdown.sh $(top_srcdir)

scan-timer-epgid:
	@$(SHELL) $(srcdir)/scan/check-timer-epgid.sh $(top_srcdir)

scan-live-displaced:
	@$(SHELL) $(srcdir)/scan/check-live-displaced.sh $(top_srcdir)

scan-record-tuner:
	@$(SHELL) $(srcdir)/scan/check-record-tuner.sh $(top_srcdir)

scan-xmltv-auto-lock:
	@$(SHELL) $(srcdir)/scan/check-xmltv-auto-lock.sh $(top_srcdir)

scan-parental-ui:
	@$(SHELL) $(srcdir)/scan/check-parental-ui.sh $(top_srcdir)

scan-version-answers:
	@$(SHELL) $(srcdir)/scan/check-version-answers.sh $(top_srcdir)

scan-list-reader-threads:
	@$(SHELL) $(srcdir)/scan/check-list-reader-threads.sh $(top_srcdir)

scan-bedit-leave:
	@$(SHELL) $(srcdir)/scan/check-bedit-leave.sh $(top_srcdir)

scan-wire-arms-top-level:
	@$(SHELL) $(srcdir)/scan/check-wire-arms-top-level.sh $(top_srcdir)

scan-script-menu-params:
	@$(SHELL) $(srcdir)/scan/check-script-menu-params.sh $(top_srcdir)

scan-channelsinit-hold:
	@$(SHELL) $(srcdir)/scan/check-channelsinit-hold.sh $(top_srcdir)

scan-web-channel-lists:
	@$(SHELL) $(srcdir)/scan/check-web-channel-lists.sh $(top_srcdir)

scan-timerd-receive-checked:
	@$(SHELL) $(srcdir)/scan/check-timerd-receive-checked.sh $(top_srcdir)

scan-bouquet-rename:
	@$(SHELL) $(srcdir)/scan/check-bouquet-rename.sh $(top_srcdir)

scan-zapit-write-checked:
	@$(SHELL) $(srcdir)/scan/check-zapit-write-checked.sh $(top_srcdir)

scan-opkg-menu-items:
	@$(SHELL) $(srcdir)/scan/check-opkg-menu-items.sh $(top_srcdir)

scan-bouquet-save-atomic:
	@$(SHELL) $(srcdir)/scan/check-bouquet-save-atomic.sh $(top_srcdir)

scan-access-store:
	@$(SHELL) $(srcdir)/scan/check-access-store.sh $(top_srcdir)

scan-mute-source:
	@$(SHELL) $(srcdir)/scan/check-mute-source.sh $(top_srcdir)

scan-channel-content-lock:
	@$(SHELL) $(srcdir)/scan/check-channel-content-lock.sh $(top_srcdir)

scan-bouquet-vector-lock:
	@$(SHELL) $(srcdir)/scan/check-bouquet-vector-lock.sh $(top_srcdir)

scan-list-reader-lock:
	@$(SHELL) $(srcdir)/scan/check-list-reader-lock.sh $(top_srcdir)

# The scan reads the tree, and then it is shown to go red: over a fixture that changes a list
# with no guard, and over one that assigns a display text directly, and to stay green over
# the same changes written the way the tree writes them.
scan-settings-list-lock:
	@$(SHELL) $(srcdir)/scan/check-settings-list-lock.sh $(top_srcdir)
	@$(SHELL) $(srcdir)/scan/check-settings-list-lock.sh $(top_srcdir) $(srcdir)/scan/fixtures/guarded-list.cpp >/dev/null \
		|| { echo "check-settings-list-lock.sh refuses a change under the guard" >&2; exit 1; }
	@for f in unguarded-list unguarded-glcd unguarded-read; do \
		if $(SHELL) $(srcdir)/scan/check-settings-list-lock.sh $(top_srcdir) $(srcdir)/scan/fixtures/$$f.cpp >/dev/null 2>&1; then \
			echo "check-settings-list-lock.sh passes $$f" >&2; exit 1; fi; \
	done

scan-settings-text-lock:
	@$(SHELL) $(srcdir)/scan/check-settings-text-lock.sh $(top_srcdir)

scan-standby-display:
	@$(SHELL) $(srcdir)/scan/check-standby-display.sh $(top_srcdir)

scan-standby-abort:
	@$(SHELL) $(srcdir)/scan/check-standby-abort.sh $(top_srcdir)

scan-standby-wake:
	@$(SHELL) $(srcdir)/scan/check-standby-wake.sh $(top_srcdir)

scan-zap-standby:
	@$(SHELL) $(srcdir)/scan/check-zap-standby.sh $(top_srcdir)

scan-timeshift-start:
	@$(SHELL) $(srcdir)/scan/check-timeshift-start.sh $(top_srcdir)

scan-timerlist-event:
	@$(SHELL) $(srcdir)/scan/check-timerlist-event.sh $(top_srcdir)

# The scan reads the menu loop, and then it is shown to go red over a loop that runs an item
# outside the clearing, also one written on a line with the clearing before it closes or
# through a reference or a plain call, and to stay green over one that clears around every run.
# The scan reads the tree, and then it is shown to go red over a reload that reads the file
# past the apply groups and to stay green over the reads the tree makes.
scan-settings-replaced:
	@$(SHELL) $(srcdir)/scan/check-settings-replaced.sh $(top_srcdir)
	@$(SHELL) $(srcdir)/scan/check-settings-replaced.sh $(top_srcdir) $(srcdir)/scan/fixtures/replaced-reload.cpp >/dev/null \
		|| { echo "check-settings-replaced.sh refuses a read inside applyReplaced" >&2; exit 1; }
	@if $(SHELL) $(srcdir)/scan/check-settings-replaced.sh $(top_srcdir) $(srcdir)/scan/fixtures/unreplaced-reload.cpp >/dev/null 2>&1; then \
		echo "check-settings-replaced.sh passes a reload past the apply groups" >&2; exit 1; fi

# The scan reads the loader, and then it is shown to go red over a loader that keeps a plain
# number for a default the box decides or installs the box source after the load, and to stay
# green over the loader as the tree writes it.
scan-loader-box-default:
	@$(SHELL) $(srcdir)/scan/check-loader-box-default.sh $(top_srcdir)
	@$(SHELL) $(srcdir)/scan/check-loader-box-default.sh $(top_srcdir) $(srcdir)/scan/fixtures/loader-row-default.cpp >/dev/null \
		|| { echo "check-loader-box-default.sh refuses the loader as the tree writes it" >&2; exit 1; }
	@if $(SHELL) $(srcdir)/scan/check-loader-box-default.sh $(top_srcdir) $(srcdir)/scan/fixtures/loader-literal-default.cpp >/dev/null 2>&1; then \
		echo "check-loader-box-default.sh passes a plain number for a default the box decides" >&2; exit 1; fi
	@if $(SHELL) $(srcdir)/scan/check-loader-box-default.sh $(top_srcdir) $(srcdir)/scan/fixtures/loader-late-source.cpp >/dev/null 2>&1; then \
		echo "check-loader-box-default.sh passes a box source installed after the load" >&2; exit 1; fi

# The scan reads the personalisation menu, and then it is shown to go red over a menu that
# writes the plugin lists itself.
scan-personalize-batch:
	@$(SHELL) $(srcdir)/scan/check-personalize-batch.sh $(top_srcdir)
	@if $(SHELL) $(srcdir)/scan/check-personalize-batch.sh $(top_srcdir) $(srcdir)/scan/fixtures/personalize-lists-direct.cpp >/dev/null 2>&1; then \
		echo "check-personalize-batch.sh passes a menu that writes the plugin lists itself" >&2; exit 1; fi

# The scan reads the module's own names and the names the plugins import from it,
# and then it is shown to go red over a plugin importing a name the module does
# not carry, once with the list on one line and once with it inside brackets.
scan-python-module-surface:
	@$(SHELL) $(srcdir)/scan/check-python-module-surface.sh $(top_srcdir)
	@if $(SHELL) $(srcdir)/scan/check-python-module-surface.sh $(top_srcdir) $(srcdir)/scan/fixtures/python-import-unknown.py >/dev/null 2>&1; then \
		echo "check-python-module-surface.sh passes a plugin importing a name the module does not carry" >&2; exit 1; fi
	@if $(SHELL) $(srcdir)/scan/check-python-module-surface.sh $(top_srcdir) $(srcdir)/scan/fixtures/python-import-unknown-bracketed.py >/dev/null 2>&1; then \
		echo "check-python-module-surface.sh passes a name the module does not carry, written inside brackets" >&2; exit 1; fi

scan-menu-busy:
	@$(SHELL) $(srcdir)/scan/check-menu-busy.sh $(top_srcdir)
	@$(SHELL) $(srcdir)/scan/check-menu-busy.sh $(top_srcdir) $(srcdir)/scan/fixtures/busy-menu-exec.cpp >/dev/null \
		|| { echo "check-menu-busy.sh refuses a loop that clears around every item" >&2; exit 1; }
	@if $(SHELL) $(srcdir)/scan/check-menu-busy.sh $(top_srcdir) $(srcdir)/scan/fixtures/unbusy-menu-exec.cpp >/dev/null 2>&1; then \
		echo "check-menu-busy.sh passes a loop that runs an item outside the clearing" >&2; exit 1; fi
	@$(SHELL) $(srcdir)/scan/check-menu-busy.sh $(top_srcdir) $(srcdir)/scan/fixtures/busy-menu-exec-oneline.cpp >/dev/null \
		|| { echo "check-menu-busy.sh refuses a loop that clears on the line of each run" >&2; exit 1; }
	@for f in unbusy-menu-exec-oneline unbusy-menu-exec-dot unbusy-menu-exec-bare unbusy-menu-exec-space; do \
		if $(SHELL) $(srcdir)/scan/check-menu-busy.sh $(top_srcdir) $(srcdir)/scan/fixtures/$$f.cpp >/dev/null 2>&1; then \
			echo "check-menu-busy.sh passes $$f, a run outside the clearing" >&2; exit 1; fi; done
