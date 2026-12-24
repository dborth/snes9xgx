/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * SdlEmulatorVideo.h
 *
 * EmulatorVideoDriver implementation for Linux: uploads the raw SNES
 * framebuffer into a SDL_GPU texture and draws it as one quad, through the
 * selected upscaling filter and scanlines.
 ***************************************************************************/
#pragma once
#include <stdint.h>
#include "../EmulatorVideoDriver.h"
#include "SdlScaleFX.h"

class SdlVideoDriver;
struct SdlTexture;

//!\ingroup grp_sdl
class SdlEmulatorVideo : public EmulatorVideoDriver
{
	public:
		SdlEmulatorVideo();
		~SdlEmulatorVideo() override;
		void init(VideoDriver* videoDriver) override;
		void resetVideo() override;
		void presentFrame(int width, int height) override;
		void readFrameRGB24(uint8_t* dst) override;
		void forceVideoUpdate() override;
		bool mapPointerToFrame(float canvasX, float canvasY, bool onGamePad, int* frameX, int* frameY) override;

	private:
		void rebuildTexture(int width, int height);
		void destroyTexture();
		void drawGame();

		SdlVideoDriver* videoDriver;
		SdlTexture* texture;
		SdlScaleFX scalefx;
		int vwidth, vheight;
		int oldvwidth, oldvheight;
		int checkVideo;
		uint32_t prevRenderedFrameCount;

		// Where the game quad is drawn: top-left x/y and size w/h, in pixels of the render target
		struct Placement { float x, y, w, h; };
		Placement placement;
		// The same rect in UI-canvas pixels: what is drawn from, and mirrored into gameScreenPng
		float quadX, quadY, quadWidth, quadHeight;
};
