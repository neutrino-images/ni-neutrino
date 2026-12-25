
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <global.h>
#include <neutrino.h>

#include <driver/framebuffer.h>

#include <gui/infoclock.h>
#include <gui/infoviewer.h>
#include <gui/timeosd.h>
#include <gui/volumebar.h>
#include <gui/osd_helpers.h>
#include <gui/radiotext_window.h>

#include <video_hal.h>

#include <coreapi/base/deps.h>
#include <coreapi/box/apply_video.h>
#include <coreapi/osd.h>

extern CInfoClock *InfoClock;
extern CTimeOSD *FileTimeOSD;
extern cVideo *videoDecoder;

namespace
{
/* The size the box draws its own screen at, handed to the settings layer.
   Registered from here because this object is where the value that survives a
   save is kept and where the act that changes the size lives; the layer below
   may not reach into a screen's own object.

   What is read and written is g_settings_osd_resolution_save and not
   g_settings.osd_resolution: the save writes that copy, and
   changeOsdResolution can force the running value down to the smaller size
   while the copy keeps what was chosen. */
class CRealOsdResolution : public coreapi::OsdResolutionSource
{
	public:
		coreapi::Status read(int &mode) const
		{
			mode = COsdHelpers::getInstance()->g_settings_osd_resolution_save;
			return coreapi::Status::Ok;
		}

		coreapi::Status write(int mode)
		{
			/* Both, and in this order: the copy is what the next save writes,
			   and the call is what the box is drawing at now. */
			COsdHelpers::getInstance()->g_settings_osd_resolution_save = mode;
			COsdHelpers::getInstance()->changeOsdResolution((uint32_t) mode);
			// The icons were cached at the size the box drew at; the screen menu clears them after the change and so must a write from elsewhere.
			CFrameBuffer::getInstance()->clearIconCache();
			return coreapi::Status::Ok;
		}

		/* The list the framebuffer built for this box, in the order of the modes.
		   Built once at start-up and left alone after, so a read from another
		   thread finds it whole. */
		coreapi::Status available(std::vector<std::pair<int, int> > &out) const
		{
			out.clear();
			const std::vector<osd_resolution_t> &sizes = CFrameBuffer::getInstance()->osd_resolutions;
			for (size_t i = 0; i < sizes.size(); i++)
				out.push_back(std::make_pair((int) sizes[i].xRes, (int) sizes[i].yRes));
			return coreapi::Status::Ok;
		}
};

CRealOsdResolution g_real_osd_resolution;
} // anonymous namespace

void installOsdResolutionSource()
{
	coreapi::setOsdResolutionSource(&g_real_osd_resolution);
}

/* The video group's standard: what the video screen did for a new mode, the
   screen redrawn in automatic mode, and no question, which stays with the
   screen. */
coreapi::Status coreapi::applicationSetVideoSystem(int system)
{
	COsdHelpers::getInstance()->setVideoSystem(system);
	COsdHelpers::getInstance()->changeOsdResolution(0, true, false);
	return coreapi::Status::Ok;
}

COsdHelpers::COsdHelpers()
{
	g_settings_osd_resolution_save	= 0;
}

COsdHelpers::~COsdHelpers()
{
}

COsdHelpers* COsdHelpers::getInstance()
{
	static COsdHelpers* osdh = NULL;
	if(!osdh)
		osdh = new COsdHelpers();

	return osdh;
}

#ifdef ENABLE_CHANGE_OSD_RESOLUTION
void COsdHelpers::changeOsdResolution(uint32_t mode, bool automode/*=false*/, bool forceOsdReset/*=false*/)
{
	OnBeforeChangeResolution();
	size_t idx = 0;
	bool resetOsd = false;
	uint32_t modeNew;

	CFrameBuffer *frameBuffer = CFrameBuffer::getInstance();

	if (automode) {
		if (g_settings.video_Mode == VIDEO_STD_AUTO)
			modeNew = OSDMODE_1080;
		else
			modeNew = g_settings_osd_resolution_save;
	}
	else {
		modeNew = mode;
	}

	int videoSystem = getVideoSystem();

	if ((g_settings.video_Mode == VIDEO_STD_AUTO) &&
	    coreapi::osd::autoModeEnabled(g_settings.enabled_auto_modes, VIDEOMENU_VIDEOMODE_OPTION_COUNT, videoSystem) &&
	    (!coreapi::osd::videoSystemNeeds1080(videoSystem)))
		modeNew = OSDMODE_720;

	idx = frameBuffer->getIndexOsdResolution(modeNew);
	/* what the framebuffer has, which need not be what was asked for */
	if (idx < frameBuffer->osd_resolutions.size())
		modeNew = frameBuffer->osd_resolutions[idx].mode;
	const bool sizeChanges = (modeNew != getOsdResolution());
	resetOsd = sizeChanges;
#if 1
	printf(">>>>>[%s:%d] osd mode: %s => %s, automode: %s, forceOsdReset: %s\n", __func__, __LINE__,
		(g_settings.osd_resolution == OSDMODE_720)?"OSDMODE_720":"OSDMODE_1080",
		(modeNew == OSDMODE_720)?"OSDMODE_720":"OSDMODE_1080",
		(automode)?"true":"false",
		(forceOsdReset)?"true":"false");
#endif
	if (forceOsdReset)
		resetOsd = true;

	if (frameBuffer->fullHdAvailable()) {
		if (frameBuffer->osd_resolutions.empty())
			return;

		if (sizeChanges)
			OnBeforeResizeOsd();

		bool ivVisible = false;
		if (g_InfoViewer && g_InfoViewer->is_visible) {
			g_InfoViewer->killTitle();
			ivVisible = true;
		}

		int switchFB = frameBuffer->setMode(frameBuffer->osd_resolutions[idx].xRes,
						    frameBuffer->osd_resolutions[idx].yRes,
						    frameBuffer->osd_resolutions[idx].bpp);

		if (switchFB == 0) {
//printf("\n>>>>>[%s:%d] New res: %dx%dx%d\n \n", __func__, __LINE__, resW, resH, bpp);
			g_settings.osd_resolution = modeNew;
			if (InfoClock)
				InfoClock->StopInfoClock(true);
			frameBuffer->Clear();
			if (resetOsd) {
				CNeutrinoApp::getInstance()->setScreenSettings();
				CNeutrinoApp::getInstance()->SetupFonts(CNeutrinoFonts::FONTSETUP_NEUTRINO_FONT);
				CVolumeHelper::getInstance()->refresh();
				if (InfoClock)
					CInfoClock::getInstance()->ClearDisplay();
				if (FileTimeOSD)
					FileTimeOSD->Init();
				if (CNeutrinoApp::getInstance()->channelList)
					CNeutrinoApp::getInstance()->channelList->ResetModules();
			}
			if (InfoClock)
				InfoClock->enableInfoClock();
		}
		if (g_InfoViewer) {
			g_InfoViewer->ResetModules();
			g_InfoViewer->start();
		}
		if (ivVisible) {
			CNeutrinoApp::getInstance()->StopSubtitles();
			g_InfoViewer->showTitle(CNeutrinoApp::getInstance()->channelList->getActiveChannel(), true, 0, true);
			CNeutrinoApp::getInstance()->StartSubtitles();
		}
		if (g_RadiotextWin) {
			delete g_RadiotextWin;
			g_RadiotextWin = new CRadioTextGUI();
			g_RadiotextWin->allowPaint(false);
		}
	}
	OnAfterChangeResolution();
}
#else
void COsdHelpers::changeOsdResolution(uint32_t, bool, bool)
{
}
#endif

int COsdHelpers::getVideoSystem()
{
	return videoDecoder->GetVideoSystem();
}

uint32_t COsdHelpers::getOsdResolution()
{
	CFrameBuffer *frameBuffer = CFrameBuffer::getInstance();
	if (frameBuffer->osd_resolutions.size() == 1)
		return 0;

	uint32_t yRes = frameBuffer->getScreenHeight(true);
	for (size_t i = 0; i < frameBuffer->osd_resolutions.size(); i++) {
		if (frameBuffer->osd_resolutions[i].yRes == yRes)
			return frameBuffer->osd_resolutions[i].mode;
	}
	return 0;
}

#define DEBUGINFO_SETVIDEOSYSTEM

int COsdHelpers::setVideoSystem(int newSystem, bool remember/* = true*/)
{
	if ((newSystem < 0) || (newSystem > VIDEO_STD_MAX))
		return -1;

	if (newSystem == getVideoSystem())
		return 0;

#ifdef DEBUGINFO_SETVIDEOSYSTEM
	int fd = CFrameBuffer::getInstance()->getFileHandle();
	fb_var_screeninfo var;
	fb_fix_screeninfo fix;

	ioctl(fd, FBIOGET_VSCREENINFO, &var);
	ioctl(fd, FBIOGET_FSCREENINFO, &fix);
	printf(">>>>>[%s - %s:%d] before SetVideoSystem:\n"
				"                var.xres        : %4d, var.yres    : %4d, var.yres_virtual: %4d\n"
				"                fix.line_length : %4d, fix.smem_len: %d Byte\n",
				__path_file__, __func__, __LINE__,
				var.xres, var.yres, var.yres_virtual,
				fix.line_length, fix.smem_len);
#endif

	int ret = videoDecoder->SetVideoSystem(newSystem, remember);

#ifdef DEBUGINFO_SETVIDEOSYSTEM
	ioctl(fd, FBIOGET_VSCREENINFO, &var);
	ioctl(fd, FBIOGET_FSCREENINFO, &fix);
	printf(">>>>>[%s - %s:%d] after SetVideoSystem:\n"
				"                var.xres        : %4d, var.yres    : %4d, var.yres_virtual: %4d\n"
				"                fix.line_length : %4d, fix.smem_len: %d Byte\n",
				__path_file__, __func__, __LINE__,
				var.xres, var.yres, var.yres_virtual,
				fix.line_length, fix.smem_len);
#endif

	return ret;
}
