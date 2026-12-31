/****************************************************************************
 * Platform Abstraction Layer (OGC driver)
 * Daryl Borth 2009-2026
 * OgcVideoDriver.cpp
 ***************************************************************************/
#include <gccore.h>
#include <ogcsys.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <unistd.h>
#include <wiiuse/wpad.h>
#include <ogc/machine/processor.h>
#include <ogc/irq.h>

#include "OgcVideoDriver.h"
#include "OgcTexFormat.h"

#ifdef HW_RVL
#include "wii/WiiPlatform.h"
#endif

#include "../../libgui/Gui.h"
#include "../../video.h"
#include "../../snes9xgx.h"

#define MAX_FB_WIDTH 640
#define MAX_FB_HEIGHT 576
#define DEFAULT_FIFO_SIZE 256 * 1024

/*** 2D Video ***/
static u32 *xfb[2] = { nullptr, nullptr }; // Double buffered
static int whichfb = 0; // Switch
static volatile unsigned int copynow = GX_FALSE;
static unsigned char gp_fifo[DEFAULT_FIFO_SIZE] ATTRIBUTE_ALIGN (32);
static Mtx GXmodelView2D;

static volatile uint32_t systemFrameTimer = 0; // incremented from the retrace callback
static bool progressive = 0;

/****************************************************************************
 * VideoThreading
 ***************************************************************************/
static lwp_t vbthread = LWP_THREAD_NULL;
static lwpq_t render_queue;          // Queue for the main thread to sleep on
static lwpq_t vb_queue;              // Queue for the VSync thread to sleep on
static volatile bool vb_done = true; // Tracks if the VSync thread has completed its wait
static volatile bool vb_wait = false; // Tracks if the VSync thread should begin waiting

/****************************************************************************
 * vbgetback
 *
 * This callback enables the emulator to keep running while waiting for a
 * vertical blank
 ***************************************************************************/
static void * vbgetback (void *)
{
	while (1)
	{
		u32 level;
		level = IRQ_Disable();
		while (!vb_wait)
		{
			LWP_ThreadSleep(vb_queue);     // Sleep safely until waitForBufferReady kicks us off
		}
		vb_wait = false;
		IRQ_Restore(level);

		VIDEO_WaitVSync();                 // Wait for video vertical blank

		level = IRQ_Disable();
		vb_done = true;
		LWP_ThreadSignal(render_queue);    // Instantly alert the main thread
		IRQ_Restore(level);
	}
	return nullptr;
}

/****************************************************************************
 * copy_to_xfb
 *
 * Stock code to copy the GX buffer to the current display mode.
 * Also increments the frameticker, as it's called for each vb.
 ***************************************************************************/
static inline void copy_to_xfb (u32)
{
	if (copynow == GX_TRUE)
	{
		GX_CopyDisp (xfb[whichfb], GX_TRUE);
		GX_Flush ();
		copynow = GX_FALSE;
		LWP_ThreadSignal(render_queue); // Wake up the main thread if it is waiting for the copy
	}
	systemFrameTimer = systemFrameTimer + 1;
}

uint32_t OgcVideoDriver::getFrameTimer()
{
    return systemFrameTimer;
}

void OgcVideoDriver::setFrameTimer(uint32_t frameTimer)
{
	systemFrameTimer = frameTimer;
}

// The retrace callback increments the timer, so any read-modify-write from
// the main thread must not be interruptible or a tick can be lost.
void OgcVideoDriver::limitFrameTimer(uint32_t maxTicks)
{
	u32 level;
	level = IRQ_Disable();
	if(systemFrameTimer > maxTicks)
		systemFrameTimer = maxTicks;
	IRQ_Restore(level);
}

void OgcVideoDriver::consumeFrameTick()
{
	u32 level;
	level = IRQ_Disable();
	if(systemFrameTimer > 0)
		systemFrameTimer = systemFrameTimer - 1;
	IRQ_Restore(level);
}

/****************************************************************************
 * setupVideoMode
 *
 * Applies the given video mode to the VI
 ***************************************************************************/
void OgcVideoDriver::setupVideoMode(GXRModeObj * mode)
{
	static u32 last_fbWidth = 0;
	static u32 last_viWidth = 0;

	// Force a video reset and XFB clear if the width was dynamically mutated
	if(videoMode == mode && last_fbWidth == mode->fbWidth && last_viWidth == mode->viWidth)
		return;

	// Detect if we are transitioning between Progressive and Interlaced
	bool mode_switch = false;
	if (videoMode != nullptr) {
		bool was_progressive = (videoMode->viTVMode & 3) == VI_NON_INTERLACE || (videoMode->viTVMode & 3) == VI_PROGRESSIVE;
		bool is_progressive = (mode->viTVMode & 3) == VI_NON_INTERLACE || (mode->viTVMode & 3) == VI_PROGRESSIVE;
		if (was_progressive != is_progressive) {
			mode_switch = true;
		}
	}

	last_fbWidth = mode->fbWidth;
	last_viWidth = mode->viWidth;

	VIDEO_SetPostRetraceCallback (nullptr);
	copynow = GX_FALSE;
	VIDEO_Configure (mode);
	VIDEO_Flush();

	// Clear framebuffers
	// Force clear the maximum allocated size (640*576*2 bytes) to YUYV Black
	// Prevents out-of-phase pink flashes when shrinking to original video mode
	u32 max_xfb_words = (MAX_FB_WIDTH * MAX_FB_HEIGHT * 2) / 4;
	for(u32 i = 0; i < max_xfb_words; i++) {
		xfb[0][i] = COLOR_BLACK;
		xfb[1][i] = COLOR_BLACK;
	}

	// Flush the CPU data cache so the VI immediately sees the cleared memory
	DCFlushRange(xfb[0], MAX_FB_WIDTH * MAX_FB_HEIGHT * 2);
	DCFlushRange(xfb[1], MAX_FB_WIDTH * MAX_FB_HEIGHT * 2);

	VIDEO_SetNextFramebuffer (xfb[0]);

	// If the hardware sync is changing, hold the black screen for one extra frame
	// to allow the TV DAC to lock before un-blanking.
	if (mode_switch) {
		VIDEO_SetBlack(true);
		VIDEO_Flush();
		VIDEO_WaitForFlush();
	}

	VIDEO_SetBlack (false);
	VIDEO_Flush ();
	VIDEO_WaitForFlush ();

	VIDEO_SetPostRetraceCallback ((VIRetraceCallback)copy_to_xfb);
	videoMode = mode;
}

/****************************************************************************
 * findVideoMode
 *
 * Finds the optimal video mode, or uses the user-specified one
 ***************************************************************************/
GXRModeObj* OgcVideoDriver::findVideoMode()
{
	GXRModeObj * mode;

	// choose the desired video mode
	switch(EmuSettings.videoMode)
	{
		case VIDEOMODE_NTSC: // NTSC (480i)
			mode = &TVNtsc480IntDf;
			break;
		case VIDEOMODE_PROGRESSIVE: // Progressive (480p)
			mode = &TVNtsc480Prog;
			break;
		case VIDEOMODE_PAL: // PAL (50Hz)
			mode = &TVPal576IntDfScale;
			break;
		case VIDEOMODE_PAL60: // PAL (60Hz)
			mode = &TVEurgb60Hz480IntDf;
			break;
		case VIDEOMODE_PROGRESSIVE_576P: // Progressive (576p)
			mode = &TVPal576ProgScale;
			break;
		default:
			mode = VIDEO_GetPreferredMode(NULL);
			break;
	}

	setTiming(mode);
	fitToTv(mode);
	return mode;
}

/****************************************************************************
 * setTiming / fitToTv
 *
 * The refresh rate follows the mode in use. A wide picture stretched by the
 * TV can use more of the line
 ***************************************************************************/
void OgcVideoDriver::setTiming(const GXRModeObj * mode)
{
	vmode_60hz = (mode->viTVMode >> 2) != VI_PAL;
	progressive = (mode->viTVMode & 3) == VI_PROGRESSIVE;
}

void OgcVideoDriver::fitToTv(GXRModeObj * mode)
{
#ifdef HW_RVL
	if (CONF_GetAspectRatio() == CONF_ASPECT_16_9)
		mode->viWidth = static_cast<WiiPlatform*>(platform)->isWiiU() ? 720 : 678;
	else
		mode->viWidth = 672;
#else
	mode->viWidth = EmuSettings.tvShape == TV_SHAPE_16_9 ? 678 : 672;
#endif

	const bool pal = (mode->viTVMode >> 2) == VI_PAL;
	mode->viXOrigin = ((pal ? VI_MAX_WIDTH_PAL : VI_MAX_WIDTH_NTSC) - mode->viWidth) / 2;
	mode->viYOrigin = ((pal ? VI_MAX_HEIGHT_PAL : VI_MAX_HEIGHT_NTSC) - mode->viHeight) / 2;
}

//! The menu's mode: the console's own, whatever Output Mode the game uses
GXRModeObj* OgcVideoDriver::findMenuMode()
{
	GXRModeObj * mode = VIDEO_GetPreferredMode(NULL);
	fitToTv(mode);
	return mode;
}

void OgcVideoDriver::startMenuVideo()
{
	Mtx44 p;
	f32 yscale;
	u32 xfbHeight;
	GXRModeObj * rmode = findMenuMode();
	setTiming(rmode);

#ifdef HW_DOL
	// TV Shape can change while we run
	tvAspect = EmuSettings.tvShape == TV_SHAPE_16_9 ? 16.0f / 9.0f : 4.0f / 3.0f;
	screenWidth = ViewTransform::CanvasWidth(screenHeight, tvAspect);
#endif

	// The emulator narrows the frame buffer of this same mode to suit the game picture
	// (OgcEmulatorVideo::resetFbWidth), so the menu has to ask for its full width back
	rmode->fbWidth = 640;

	setupVideoMode(rmode); // reconfigure VI

	// clears the bg to color and clears the z buffer
	GXColor background = {0, 0, 0, 255};
	GX_SetCopyClear (background, GX_MAX_Z24);

	GX_SetScissor(0,0,videoMode->fbWidth,videoMode->efbHeight);
	GX_SetDispCopyFrame2Field(videoMode->copy_interlaced);
	GX_SetDispCopySrc(0,0,videoMode->fbWidth,videoMode->efbHeight);
	yscale = GX_GetYScaleFactor(videoMode->efbHeight,videoMode->xfbHeight);
	xfbHeight = GX_SetDispCopyYScale(yscale);
	GX_SetDispCopyDst(videoMode->fbWidth,xfbHeight);
	static u8 lightFilter[7] = { 0, 8, 11, 26, 11, 8, 0 };
	GX_SetCopyFilter(videoMode->aa, videoMode->sample_pattern, GX_TRUE, videoMode->xfbMode == VI_XFBMODE_DF ? lightFilter : videoMode->vfilter);
	GX_SetFieldMode(videoMode->field_rendering,((videoMode->viHeight/videoMode->efbHeight==2)?GX_ENABLE:GX_DISABLE));

	if (videoMode->aa)
		GX_SetPixelFmt(GX_PF_RGB565_Z16, GX_ZC_LINEAR);
	else
		GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);

	// setup the vertex descriptor
	// tells the flipper to expect direct data
	GX_ClearVtxDesc();
	GX_InvVtxCache ();
	GX_InvalidateTexAll();

	GX_SetVtxDesc(GX_VA_TEX0, GX_NONE);
	GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
	GX_SetVtxDesc (GX_VA_CLR0, GX_DIRECT);

	GX_SetVtxAttrFmt (GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
	GX_SetVtxAttrFmt (GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
	GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
	GX_SetZMode (GX_FALSE, GX_LEQUAL, GX_TRUE);

	GX_SetNumChans(1);
	GX_SetNumTexGens(1);
	GX_SetNumTevStages(1);
	GX_SetTevOp (GX_TEVSTAGE0, GX_PASSCLR);
	GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
	GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);

	guMtxIdentity(GXmodelView2D);
	guMtxTransApply (GXmodelView2D, GXmodelView2D, 0.0F, 0.0F, -50.0F);
	GX_LoadPosMtxImm(GXmodelView2D,GX_PNMTX0);

	guOrtho(p,0,screenHeight,0,screenWidth,0,300);
	GX_LoadProjectionMtx(p, GX_ORTHOGRAPHIC);

	// Refitted each time, as the video mode can be changed in the settings. The canvas may
	// overhang the frame buffer by a pixel at the sides
	setView(ViewTransform::Fit(screenWidth, screenHeight, videoMode->fbWidth, videoMode->efbHeight, tvAspect));
	GX_SetViewport(view.x,view.y,view.width,view.height,0,1);
	GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
	GX_SetAlphaUpdate(GX_TRUE);
}

void OgcVideoDriver::waitForBufferReady()
{
	u32 level;

	level = IRQ_Disable();
	while (!vb_done || (copynow == GX_TRUE))
	{
		LWP_ThreadSleep(render_queue); // Halts main thread with 0 CPU load until signals occur
	}
	IRQ_Restore(level);

	// Guarantee the GPU has fully finished rendering the previous frame
	// before we begin swizzling new data into texture memory
	GX_DrawDone();
	OgcFreeRetiredMeshes();

	whichfb ^= 1;
}

void OgcVideoDriver::presentBuffer()
{
	VIDEO_SetNextFramebuffer (xfb[whichfb]);
	VIDEO_Flush ();
	copynow = GX_TRUE;

	// Reset state and signal background VSync thread to begin waiting for next blanking interval
	u32 level;
	level = IRQ_Disable();
	vb_done = false;
	vb_wait = true;
	LWP_ThreadSignal(vb_queue);
	IRQ_Restore(level);
}

OgcVideoDriver::OgcVideoDriver()
    : screenWidth(0), screenHeight(0), imageRenderer(nullptr), glyphRenderer(nullptr), emulatorVideo(nullptr)
{

}

OgcVideoDriver::~OgcVideoDriver()
{
	delete imageRenderer;
	delete glyphRenderer;
}

void OgcVideoDriver::init(int canvasHeight, DisplayAspect aspect)
{
	screenHeight = canvasHeight;
	emulatorVideo = new OgcEmulatorVideo();
	emulatorVideo->init(this);

	VIDEO_Init();

	// Allocate the video buffers
	xfb[0] = (u32 *) memalign(32, MAX_FB_WIDTH*MAX_FB_HEIGHT*2);
	xfb[1] = (u32 *) memalign(32, MAX_FB_WIDTH*MAX_FB_HEIGHT*2);
	DCInvalidateRange(xfb[0], MAX_FB_WIDTH*MAX_FB_HEIGHT*2);
	DCInvalidateRange(xfb[1], MAX_FB_WIDTH*MAX_FB_HEIGHT*2);
	xfb[0] = (u32 *) MEM_K0_TO_K1 (xfb[0]);
	xfb[1] = (u32 *) MEM_K0_TO_K1 (xfb[1]);

	GXRModeObj *rmode = findMenuMode();
	setTiming(rmode);

#ifdef HW_RVL
if (CONF_GetAspectRatio() == CONF_ASPECT_16_9 && (*(u32*)(0xCD8005A0) >> 16) == 0xCAFE) // Wii U
{
	write32(0xd8006a0, 0x30000004), mask32(0xd8006a8, 0, 2);
}
#endif

	setupVideoMode(rmode);

	// The shape of the TV. The Wii has a setting for it; a GameCube has to be told
	float detected = 4.0f / 3.0f;
	#ifdef HW_RVL
	if (CONF_GetAspectRatio() == CONF_ASPECT_16_9)
		detected = 16.0f / 9.0f;
	#endif
	tvAspect = ViewTransform::AspectOf(aspect, detected);
	screenWidth = ViewTransform::CanvasWidth(canvasHeight, tvAspect);
	setView(ViewTransform::Fit(screenWidth, canvasHeight, rmode->fbWidth, rmode->efbHeight, tvAspect));

	// Setup synchronization queues
	LWP_InitQueue(&render_queue);
	LWP_InitQueue(&vb_queue);
	vb_done = true;
	LWP_CreateThread (&vbthread, vbgetback, NULL, NULL, 0, 68);

	// Initialize GX
	GXColor background = { 0, 0, 0, 0xff };
	memset (&gp_fifo, 0, DEFAULT_FIFO_SIZE);
	GX_Init (&gp_fifo, DEFAULT_FIFO_SIZE);
	GX_SetCopyClear (background, GX_MAX_Z24);
	GX_SetDispCopyGamma (GX_GM_1_0);
	GX_SetCullMode (GX_CULL_NONE);

	imageRenderer = new OgcImageRenderer();
	glyphRenderer = new OgcGlyphRenderer();
}

void OgcVideoDriver::shutdown()
{
	GX_AbortFrame();
	GX_Flush();
	OgcFreeRetiredMeshes(); // the abort left the GPU idle

	VIDEO_SetBlack(TRUE);
	VIDEO_Flush();
}

void OgcVideoDriver::renderMenu()
{
	whichfb ^= 1; // flip framebuffer
	GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
	GX_SetColorUpdate(GX_TRUE);
	GX_CopyDisp(xfb[whichfb],GX_TRUE);
	GX_DrawDone();
	OgcFreeRetiredMeshes();
	VIDEO_SetNextFramebuffer(xfb[whichfb]);
	VIDEO_Flush();
	VIDEO_WaitForFlush();
}

void OgcVideoDriver::clearScreen(const PixelColor& color)
{
    GXColor background = { color.r, color.g, color.b, color.a };
    GX_SetCopyClear(background, GX_MAX_Z24);
}

void* OgcImageRenderer::createTexture(int width, int height)
{
	int padWidth = width + (4 - width % 4) % 4;
	int padHeight = height + (4 - height % 4) % 4;
	int len = (padWidth * padHeight) * 4;
	if (len % 32) len += (32 - len % 32);
	return memalign(32, len);
}

// GX RGBA8 textures are stored as 4x4 tiles, each tile split into a 32-byte
// AR plane followed by a 32-byte GB plane. Both loadTextureData() and
// fillTexture() write into that same layout; this just computes the byte
// offset of tile-relative pixel (x,y)'s AR pair within the buffer (the GB
// pair for the same pixel sits at offset+32).
static inline uint32_t OgcTiledPixelOffset(int x, int y, int padWidth)
{
	return ((((y >> 2) * (padWidth >> 2) + (x >> 2)) << 5) + ((y & 3) << 2) + (x & 3)) << 1;
}

size_t OgcImageRenderer::textureBytes(int width, int height, TextureFormat format) const
{
	switch(format)
	{
		case TextureFormat::RGB565: return OgcTexFormat::rgb565Bytes(width, height);
		case TextureFormat::RGBA8: return OgcTexFormat::rgba8Bytes(width, height);
	}
	return 0;
}

void * OgcImageRenderer::createTextureInPool(TexturePool & fromPool, int width, int height)
{
	// drawTexture() only knows the pool it was given with setTexturePool(): a slot of any other pool would be drawn as RGBA8
	if(&fromPool != pool || fromPool.format() != TextureFormat::RGB565 || width > fromPool.maxWidth() || height > fromPool.maxHeight())
		return nullptr;
	return fromPool.acquire();
}

u8 OgcImageRenderer::gxFormatOf(void * texture) const
{
	if(pool && pool->owns(texture))
		return GX_TF_RGB565;
	return GX_TF_RGBA8;
}

void OgcImageRenderer::loadTextureData(void* texture, const uint8_t* rgba, int width, int height)
{
	if(!texture || !rgba) return;
	if(pool && pool->owns(texture))
	{
		if(width > pool->maxWidth() || height > pool->maxHeight())
			return;	// would run past the end of the slot
		OgcTexFormat::rgbaToRgb565((uint8_t*)texture, rgba, width, height);
		DCFlushRange(texture, OgcTexFormat::rgb565Bytes(width, height));
		return;
	}
	uint8_t* dst = (uint8_t*)texture;
	int padWidth = width + (4 - width % 4) % 4;
	int padHeight = height + (4 - height % 4) % 4;

	for (int y = 0; y < padHeight; y++) {
		for (int x = 0; x < padWidth; x++) {
			uint32_t offset = OgcTiledPixelOffset(x, y, padWidth);
			if (y >= height || x >= width) {
				dst[offset] = 0; dst[offset+1] = 255; dst[offset+32] = 255; dst[offset+33] = 255;
			} else {
				const uint8_t* src = rgba + (y * width + x) * 4;
				dst[offset]   = src[3]; // A
				dst[offset+1] = src[0]; // R
				dst[offset+32] = src[1]; // G
				dst[offset+33] = src[2]; // B
			}
		}
	}

	int len = (padWidth * padHeight) * 4;
	if (len % 32) len += (32 - len % 32);
	DCFlushRange(dst, len);
}

void OgcImageRenderer::fillTexture(void* texture, int width, int height, ImageRenderer::PixelSourceFn source, void* userdata)
{
	if(!texture || !source) return;
	if(pool && pool->owns(texture)) return;	// pooled textures are filled from decoded images only
	uint8_t* dst = (uint8_t*)texture;
	int padWidth = width + (4 - width % 4) % 4;
	int padHeight = height + (4 - height % 4) % 4;

	PixelColor c;
	for (int y = 0; y < padHeight; y++) {
		for (int x = 0; x < padWidth; x++) {
			uint32_t offset = OgcTiledPixelOffset(x, y, padWidth);
			if (y >= height || x >= width) {
				dst[offset] = 0; dst[offset+1] = 255; dst[offset+32] = 255; dst[offset+33] = 255;
				continue;
			}

			source(x, y, &c, userdata);
			dst[offset]    = c.a;
			dst[offset+1]  = c.r;
			dst[offset+32] = c.g;
			dst[offset+33] = c.b;
		}
	}

	int len = (padWidth * padHeight) * 4;
	if (len % 32) len += (32 - len % 32);
	DCFlushRange(dst, len);
}

void OgcImageRenderer::destroyTexture(void * texture)
{
	if(texture && pool && pool->owns(texture))
	{
		pool->release(texture);
		return;
	}
	if(texture)
		free(texture);
}

void OgcImageRenderer::drawTexture(void * texture, float xpos, float ypos, uint16_t width, uint16_t height, float degrees, float scaleX, float scaleY, uint8_t alpha)
{
	if(!texture)
		return;

	GXTexObj texObj;

	GX_InitTexObj(&texObj, texture, width, height, gxFormatOf(texture), GX_CLAMP, GX_CLAMP, GX_FALSE);
	GX_LoadTexObj(&texObj, GX_TEXMAP0);
	GX_InvalidateTexAll();

	GX_SetTevOp (GX_TEVSTAGE0, GX_MODULATE);
	GX_SetVtxDesc (GX_VA_TEX0, GX_DIRECT);

	Mtx m,m1,m2, mv;
	width  >>= 1;
	height >>= 1;

	guMtxScale(m1, scaleX, scaleY, 1.0);
	guVector axis = (guVector) {0 , 0, 1 };
	guMtxRotAxisDeg (m2, &axis, degrees);
	guMtxConcat(m2,m1,m);

	guMtxTransApply(m,m, xpos+width,ypos+height,0);
	guMtxConcat (GXmodelView2D, m, mv);
	GX_LoadPosMtxImm (mv, GX_PNMTX0);

	GX_Begin(GX_QUADS, GX_VTXFMT0,4);
	GX_Position3f32(-width, -height,  0);
	GX_Color4u8(0xFF,0xFF,0xFF,alpha);
	GX_TexCoord2f32(0, 0);

	GX_Position3f32(width, -height,  0);
	GX_Color4u8(0xFF,0xFF,0xFF,alpha);
	GX_TexCoord2f32(1, 0);

	GX_Position3f32(width, height,  0);
	GX_Color4u8(0xFF,0xFF,0xFF,alpha);
	GX_TexCoord2f32(1, 1);

	GX_Position3f32(-width, height,  0);
	GX_Color4u8(0xFF,0xFF,0xFF,alpha);
	GX_TexCoord2f32(0, 1);
	GX_End();
	GX_LoadPosMtxImm (GXmodelView2D, GX_PNMTX0);

	GX_SetTevOp (GX_TEVSTAGE0, GX_PASSCLR);
	GX_SetVtxDesc (GX_VA_TEX0, GX_NONE);
}

void OgcImageRenderer::drawTextureQuad(void * texture, uint16_t width, uint16_t height, const float corners[8], const float uvs[8], uint8_t alpha)
{
	if(!texture)
		return;

	GXTexObj texObj;

	GX_InitTexObj(&texObj, texture, width, height, gxFormatOf(texture), GX_CLAMP, GX_CLAMP, GX_FALSE);
	GX_LoadTexObj(&texObj, GX_TEXMAP0);
	GX_InvalidateTexAll();

	GX_SetTevOp (GX_TEVSTAGE0, GX_MODULATE);
	GX_SetVtxDesc (GX_VA_TEX0, GX_DIRECT);

	// the corners are already in design pixels: the default 2D view maps them as they are
	GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
	for(int i = 0; i < 4; i++)
	{
		GX_Position3f32(corners[i * 2], corners[i * 2 + 1], 0);
		GX_Color4u8(0xFF, 0xFF, 0xFF, alpha);
		GX_TexCoord2f32(uvs[i * 2], uvs[i * 2 + 1]);
	}
	GX_End();

	GX_SetTevOp (GX_TEVSTAGE0, GX_PASSCLR);
	GX_SetVtxDesc (GX_VA_TEX0, GX_NONE);
}

void OgcImageRenderer::drawRectangle(float x, float y, float width, float height, PixelColor color)
{
	long n = 4;
	float x2 = x+width;
	float y2 = y+height;
	guVector v[] = {{x,y,0.0f}, {x2,y,0.0f}, {x2,y2,0.0f}, {x,y2,0.0f}, {x,y,0.0f}};

	GX_Begin(GX_TRIANGLEFAN, GX_VTXFMT0, n);
	for(long i=0; i<n; ++i)
	{
		GX_Position3f32(v[i].x, v[i].y,  v[i].z);
		GX_Color4u8(color.r, color.g, color.b, color.a);
	}
	GX_End();
}

void OgcImageRenderer::drawMesh(const MeshVertex* vertices, size_t count)
{
	// Same GX state as drawRectangle(): TEV pass-through of the per-vertex color,
	// no texture coordinates, culling off. A GX_Begin() takes at most 65535
	// vertices, which is also a multiple of 3, so a long list splits cleanly.
	if(!vertices)
		return;
	count -= count % 3;

	while(count > 0)
	{
		const uint16_t n = (uint16_t)(count > 65535 ? 65535 : count);

		GX_Begin(GX_TRIANGLES, GX_VTXFMT0, n);
		for(uint16_t i = 0; i < n; ++i)
		{
			const MeshVertex& v = vertices[i];
			GX_Position3f32(v.x, v.y, 0.0f);
			GX_Color4u8(v.c.r, v.c.g, v.c.b, v.c.a);
		}
		GX_End();

		vertices += n;
		count -= n;
	}
}

// A mesh kept as a GX display list: the GX_Begin()/vertex/GX_End() commands recorded once, then
// replayed by the GPU reading them straight from memory, so drawing one costs the CPU a matrix
// load and a call command instead of 16 bytes through the FIFO for every vertex.
struct OgcMesh
{
	void * list;
	u32 size;
	OgcMesh * next; //!< Link in the retired list
};

static OgcMesh * retiredMeshes = nullptr;

void * OgcImageRenderer::createMesh(const MeshVertex* vertices, size_t count)
{
	if(!vertices)
		return nullptr;
	count -= count % 3;
	if(count == 0)
		return nullptr;

	// Each GX_Begin() is a 3-byte command followed by 16 bytes per vertex (3 floats and RGBA8).
	// A display list must start on a 32-byte boundary and be a multiple of 32 bytes long; the
	// extra 32 is room for the padding GX_EndDispList() adds.
	const size_t begins = (count + 65534) / 65535;
	const size_t bytes = (begins * 3 + count * 16 + 63) & ~(size_t)31;

	void * list = memalign(32, bytes);
	if(!list)
		return nullptr;

	// Recorded from the current GX state, which is the menu's: the same vertex description and
	// format drawMesh() relies on. Not tied to the matrix; that is loaded per draw.
	DCInvalidateRange(list, bytes);
	GX_BeginDispList(list, bytes);
	const MeshVertex * v = vertices;
	size_t left = count;
	while(left > 0)
	{
		const uint16_t n = (uint16_t)(left > 65535 ? 65535 : left);

		GX_Begin(GX_TRIANGLES, GX_VTXFMT0, n);
		for(uint16_t i = 0; i < n; ++i)
		{
			GX_Position3f32(v[i].x, v[i].y, 0.0f);
			GX_Color4u8(v[i].c.r, v[i].c.g, v[i].c.b, v[i].c.a);
		}
		GX_End();

		v += n;
		left -= n;
	}
	const u32 used = GX_EndDispList();
	if(used == 0) // didn't fit
	{
		free(list);
		return nullptr;
	}
	DCFlushRange(list, used);

	OgcMesh * m = (OgcMesh *)malloc(sizeof(OgcMesh));
	if(!m)
	{
		free(list);
		return nullptr;
	}
	m->list = list;
	m->size = used;
	m->next = nullptr;
	return m;
}

void OgcImageRenderer::destroyMesh(void * mesh)
{
	OgcMesh * m = (OgcMesh *)mesh;
	if(!m)
		return;

	// The GPU may not have read the list yet; OgcFreeRetiredMeshes() frees it once it has
	u32 level;
	level = IRQ_Disable();
	m->next = retiredMeshes;
	retiredMeshes = m;
	IRQ_Restore(level);
}

void OgcFreeRetiredMeshes()
{
	u32 level;
	level = IRQ_Disable();
	OgcMesh * m = retiredMeshes;
	retiredMeshes = nullptr;
	IRQ_Restore(level);

	while(m)
	{
		OgcMesh * next = m->next;
		free(m->list);
		free(m);
		m = next;
	}
}

void OgcImageRenderer::drawMeshInstance(void * mesh, float x, float y, float scaleX, float scaleY)
{
	const OgcMesh * m = (const OgcMesh *)mesh;
	if(!m)
		return;

	// Place the mesh with the position matrix, the way drawTexture() places a quad, instead of
	// transforming every vertex on the CPU
	Mtx t, mv;
	guMtxScale(t, scaleX, scaleY, 1.0f);
	guMtxTransApply(t, t, x, y, 0.0f);
	guMtxConcat(GXmodelView2D, t, mv);
	GX_LoadPosMtxImm(mv, GX_PNMTX0);
	GX_CallDispList(m->list, m->size);
	GX_LoadPosMtxImm(GXmodelView2D, GX_PNMTX0);
}
