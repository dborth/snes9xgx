/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * NxEmulatorVideo.h
 *
 * EmulatorVideoDriver implementation for the Switch: uploads the raw SNES
 * framebuffer into a deko3d texture and draws it as one quad, through the
 * selected upscaling filter and scanlines.
 ***************************************************************************/
#pragma once
#include <stdint.h>
#include "../EmulatorVideoDriver.h"
#include "NxScaleFX.h"

class NxVideoDriver;
struct NxTexture;

//!\ingroup grp_nx
class NxEmulatorVideo : public EmulatorVideoDriver
{
	public:
		NxEmulatorVideo();
		~NxEmulatorVideo() override;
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

		NxVideoDriver* videoDriver;
		NxTexture* texture;
		NxScaleFX scalefx;
		int vwidth, vheight;
		int oldvwidth, oldvheight;
		int checkVideo;
		int placedHeight = 0; // target height the placement was computed for
		uint32_t prevRenderedFrameCount;

		// Where the game quad is drawn: top-left x/y and size w/h, in pixels of the render target
		struct Placement { float x, y, w, h; };
		Placement placement;
		// The same rect in UI-canvas pixels: what is drawn from, and mirrored into gameScreenPng
		float quadX, quadY, quadWidth, quadHeight;
};
