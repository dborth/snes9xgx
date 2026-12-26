/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * NxEmulatorVideo.cpp
 ***************************************************************************/
#include <math.h>
#include <algorithm>
#include "NxEmulatorVideo.h"
#include "NxVideoDriver.h"
#include "NxUpscaleFilters.h"
#include "../../snes9xgx.h"
#include "../../video.h"
#include "snes9x/snes9x.h"
#include "snes9x/memmap.h"
#include "snes9x/gfx.h"
#include "snes9x/ppu.h"

namespace
{
	// Darkness of the scanline gaps (0..1) when Scanline Overlay is on
	const float SCANLINE_STRENGTH = 0.5f;

	// The units the saved Screen Position (videoXshift/videoYshift) settings are defined in: one unit is
	// 1/640 of the screen width, 1/480 of the screen height. Same on every platform, so a saved shift
	// looks the same everywhere.
	const float SHIFT_UNITS_X = 640.0f;
	const float SHIFT_UNITS_Y = 480.0f;

	// "16:9" correction: picture aspect for a 240-line frame
	const float PICTURE_ASPECT_240 = 4.0f / 3.0f;
	const float PICTURE_LINES = 240.0f;

	struct FrameFill { int width, height; };

	// Expands the emulator's raw 15-bit RGB555 framebuffer (bit 15 unused) straight into the upload memory
	void FillFrame(uint8_t * dst, void * context)
	{
		const FrameFill & f = *static_cast<FrameFill *>(context);
		const uint8_t* srcBase = reinterpret_cast<const uint8_t*>(GFX.Screen);
		for (int y = 0; y < f.height; y++)
		{
			const uint16_t* srcRow = reinterpret_cast<const uint16_t*>(srcBase + y * EXT_PITCH);
			for (int x = 0; x < f.width; x++)
			{
				const uint16_t color = srcRow[x];
				const uint8_t r = (color >> 10) & 0x1F;
				const uint8_t g = (color >> 5) & 0x1F;
				const uint8_t b = color & 0x1F;
				*dst++ = (r << 3) | (r >> 2);
				*dst++ = (g << 3) | (g >> 2);
				*dst++ = (b << 3) | (b >> 2);
				*dst++ = 0xFF;
			}
		}
	}
}

NxEmulatorVideo::NxEmulatorVideo()
	: videoDriver(nullptr), texture(nullptr)
	, vwidth(100), vheight(100), oldvwidth(0), oldvheight(0)
	, checkVideo(0), prevRenderedFrameCount(0)
	, placement{ 0, 0, 0, 0 }
	, quadX(0), quadY(0), quadWidth(0), quadHeight(0)
{
}

NxEmulatorVideo::~NxEmulatorVideo()
{
	destroyTexture();
}

void NxEmulatorVideo::init(VideoDriver* driver)
{
	videoDriver = static_cast<NxVideoDriver*>(driver);
	vwidth = 100;
	vheight = 100;
}

/****************************************************************************
 * forceVideoUpdate
 *
 * Forces the next presentFrame() to rebuild scaling/texture state, and
 * primes the "have we actually rendered a frame yet" check so presentFrame
 * doesn't try to draw a texture before the core has produced one (eg. right
 * after a ROM load).
 ***************************************************************************/
void NxEmulatorVideo::forceVideoUpdate()
{
	checkVideo = 2;
	prevRenderedFrameCount = IPPU.RenderedFramesCount;
}

/****************************************************************************
 * resetVideo
 *
 * Computes where the game quad goes on the screen, in physical pixels
 * (placement), from the current vheight and EmuSettings' aspect ratio /
 * zoom / shift options.
 *
 *   None:             fill the screen (stretch)
 *   16:9:             picture aspect 4:3 * 240/lines, fitted inside the screen
 *   16:9 Fixed Ratio: largest whole-number scale that fits, square pixels
 *                     (docked: 4x = 1024x896, handheld: 3x = 768x672)
 *
 * quadX/Y/Width/Height (and gameScreenPng) are the same placement in UI-canvas
 * pixels. They only exist for the menu's game screenshot, which lives in
 * canvas space; nothing is drawn from them.
 ***************************************************************************/
void NxEmulatorVideo::resetVideo()
{
	const bool tallField = (vheight == 224 || vheight == 448);
	const float baseHeight = tallField ? 224.0f : 239.0f;

	const float targetW = (float)videoDriver->getTargetWidth();
	const float targetH = (float)videoDriver->getTargetHeight();
	placedHeight = videoDriver->getTargetHeight();
	float w, h;
	bool pixelExact = false;

	if (EmuSettings.videoAspectRatioCorrection == VIDEO_ASPECT_RATIO_CORRECTION_16_9_FIXED)
	{
		// Largest whole scale that fits both axes (never below 1x)
		const float scale = std::max(1.0f,
			std::min(floorf(targetW / (float)SNES_WIDTH), floorf(targetH / baseHeight)));
		w = (float)SNES_WIDTH * scale;
		h = baseHeight * scale;
		pixelExact = true;
	}
	else
	{
		if (EmuSettings.videoAspectRatioCorrection == VIDEO_ASPECT_RATIO_CORRECTION_16_9)
		{
			// Fit the picture inside the screen at its own aspect ratio
			const float pictureAspect = PICTURE_ASPECT_240 * (PICTURE_LINES / baseHeight);
			const float targetAspect = targetW / targetH;
			if (targetAspect > pictureAspect)
			{
				h = targetH;
				w = targetH * pictureAspect;
			}
			else
			{
				w = targetW;
				h = targetW / pictureAspect;
			}
		}
		else
		{
			// No correction: the picture fills the whole screen
			w = targetW;
			h = targetH;
		}

		w *= EmuSettings.videoZoomHor;
		h *= EmuSettings.videoZoomVert;
	}

	// Positive shift moves the picture right / down
	float x = (targetW - w) * 0.5f + EmuSettings.videoXshift * (targetW / SHIFT_UNITS_X);
	float y = (targetH - h) * 0.5f + EmuSettings.videoYshift * (targetH / SHIFT_UNITS_Y);

	// Whole screen pixels, so pixel-exact output and the scanlines line up with the screen's rows
	x = floorf(x + 0.5f);
	y = floorf(y + 0.5f);
	if (!pixelExact)
	{
		w = floorf(w + 0.5f);
		h = floorf(h + 0.5f);
	}

	placement = { x, y, w, h };

	const ViewTransform& view = videoDriver->getTargetView();
	quadX = (placement.x - view.x) / view.scaleX;
	quadY = (placement.y - view.y) / view.scaleY;
	quadWidth = placement.w / view.scaleX;
	quadHeight = placement.h / view.scaleY;

	// Record where/how big the quad is so we can composite gameScreenPng
	// back at the exact spot and size it was actually drawn at.
	gameScreenPng.width = vwidth;
	gameScreenPng.height = vheight;
	gameScreenPng.scaleX = quadWidth / (float)vwidth;
	gameScreenPng.scaleY = quadHeight / (float)vheight;
	gameScreenPng.xoffset = (int)((quadX + quadWidth / 2.0f) - videoDriver->getScreenWidth() / 2.0f);
	gameScreenPng.yoffset = (int)((quadY + quadHeight / 2.0f) - videoDriver->getScreenHeight() / 2.0f);
}

/****************************************************************************
 * mapPointerToFrame
 *
 * The pointer is reported in UI-canvas coordinates. The canvas's place on the
 * screen gives a screen position, which is mapped through the game's
 * placement to a position in the SNES coordinate space.
 ***************************************************************************/
bool NxEmulatorVideo::mapPointerToFrame(float canvasX, float canvasY, bool, int* frameX, int* frameY)
{
	if (!frameX || !frameY)
		return false;
	if (placement.w <= 0.0f || placement.h <= 0.0f) // resetVideo() hasn't run yet
		return false;

	const ViewTransform& view = videoDriver->getTargetView();
	const float px = view.x + canvasX * view.scaleX;
	const float py = view.y + canvasY * view.scaleY;

	float u = (px - placement.x) / placement.w;
	float v = (py - placement.y) / placement.h;
	u = u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u);
	v = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);

	const int gunHeight = PPU.ScreenHeight > 0 ? PPU.ScreenHeight : SNES_HEIGHT;
	int x = (int)(u * SNES_WIDTH);
	int y = (int)(v * gunHeight);
	if (x > SNES_WIDTH - 1) x = SNES_WIDTH - 1;
	if (y > gunHeight - 1) y = gunHeight - 1;

	*frameX = x;
	*frameY = y;
	return true;
}

/****************************************************************************
 * rebuildTexture / destroyTexture
 *
 * The game texture is recreated only when the emulator's rendered
 * width/height actually changes (see presentFrame), not every frame.
 ***************************************************************************/
void NxEmulatorVideo::destroyTexture()
{
	if (!texture)
		return;

	// Handed back through the renderer: it is held until the frame that may still draw it has retired
	videoDriver->retireTexture(texture);
	texture = nullptr;
}

void NxEmulatorVideo::rebuildTexture(int width, int height)
{
	destroyTexture();
	if (width <= 0 || height <= 0)
		return;

	texture = videoDriver->createTexture(width, height, false);
}

/****************************************************************************
 * drawGame
 *
 * Records the uploaded frame, through the selected filters, into the screen
 ***************************************************************************/
void NxEmulatorVideo::drawGame()
{
	const bool sharp = EmuSettings.videoUpscalingFilter == UPSCALE_SHARP_BILINEAR;
	const float scanlines = EmuSettings.videoScanlines ? SCANLINE_STRENGTH : 0.0f;
	bool linear = EmuSettings.videoBilinearFilter || sharp;
	const NxTexture* source = texture;

	videoDriver->useTargetResolution();

	// The ScaleFX passes draw offscreen, so they go first
	if (EmuSettings.videoUpscalingFilter != UPSCALE_SCALEFX)
		scalefx.release();
	else if (scalefx.run(videoDriver, texture))
	{
		source = scalefx.output();
		linear = true; // the 3x result is resampled to the quad
	}

	// The picture may not fill the screen (aspect correction, zoom): the rest is black
	const float canvasWidth = (float)videoDriver->getScreenWidth();
	const float canvasHeight = (float)videoDriver->getScreenHeight();
	const float screen[8] = { 0, 0, canvasWidth, 0, canvasWidth, canvasHeight, 0, canvasHeight };
	videoDriver->drawQuad(NxVideoDriver::Pipeline::Color, nullptr, screen, PixelColor{ 0, 0, 0, 255 });

	const float quad[8] = { quadX, quadY, quadX + quadWidth, quadY, quadX + quadWidth, quadY + quadHeight, quadX, quadY + quadHeight };
	if (sharp || scanlines > 0.0f)
		videoDriver->drawFiltered(source, quad, linear, placement.w, placement.h, sharp, scanlines, (float)texture->height);
	else
		videoDriver->drawQuad(NxVideoDriver::Pipeline::Texture, source, quad, PixelColor{ 255, 255, 255, 255 }, nullptr, linear);
}

/****************************************************************************
 * presentFrame
 ***************************************************************************/
void NxEmulatorVideo::presentFrame(int width, int height)
{
	vwidth = width;
	vheight = height;

	if (checkVideo == 2 && IPPU.RenderedFramesCount == prevRenderedFrameCount)
		return; // we haven't rendered any frames yet, so we can't draw anything!

	if (oldvwidth != vwidth || oldvheight != vheight) // if rendered width/height changes, update scaling
		checkVideo = 1;
	if (placedHeight != videoDriver->getTargetHeight()) // docked or undocked
		checkVideo = 1;

	if (checkVideo) // if we get back from the menu, and have rendered at least 1 frame
	{
		resetVideo(); // reset scaling to emulator rendering settings
		rebuildTexture(vwidth, vheight);
		oldvwidth = vwidth;
		oldvheight = vheight;
		checkVideo = 0;
	}

	if (videoDriver->isForeground() && texture)
	{
		FrameFill fill = { vwidth, vheight };
		videoDriver->uploadTextureFilled(texture, vwidth, vheight, FillFrame, &fill);
		drawGame();
	}

	videoDriver->endFrame();
}

/****************************************************************************
 * readFrameRGB24
 *
 * Converts straight from the emulator's raw framebuffer (same source as
 * the upload) rather than reading back the texture
 ***************************************************************************/
void NxEmulatorVideo::readFrameRGB24(uint8_t* dst)
{
	const uint8_t* srcBase = reinterpret_cast<const uint8_t*>(GFX.Screen);
	const int width = gameScreenPng.width;
	const int height = gameScreenPng.height;

	for (int y = 0; y < height; y++)
	{
		const uint16_t* srcRow = reinterpret_cast<const uint16_t*>(srcBase + y * EXT_PITCH);
		for (int x = 0; x < width; x++)
		{
			const uint16_t color = srcRow[x];
			const uint8_t r = (color >> 10) & 0x1F;
			const uint8_t g = (color >> 5) & 0x1F;
			const uint8_t b = color & 0x1F;
			const int outIdx = (y * width + x) * 3;
			dst[outIdx]     = (r << 3) | (r >> 2);
			dst[outIdx + 1] = (g << 3) | (g >> 2);
			dst[outIdx + 2] = (b << 3) | (b >> 2);
		}
	}
}
