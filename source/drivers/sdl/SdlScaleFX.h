/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2026
 *
 * SdlScaleFX.h
 *
 * Sp00kyFox's 5-pass ScaleFX (MIT) for Linux (SDL_GPU):
 *
 *   SRC (RGBA8) -> P0 metrics -> P1 strength -> P2 resolve -> P3 selectors
 *       -> P4 subpixel output (3x)
 ***************************************************************************/
#pragma once

struct SdlTexture;
class SdlVideoDriver;

//!Owns the offscreen targets of the ScaleFX passes. The caller draws output() to the screen.
//!\\ingroup grp_sdl
class SdlScaleFX
{
	public:
		SdlScaleFX();
		~SdlScaleFX();

		//!Records the five passes into the current frame.
		//!\\return false if the targets could not be allocated: draw the source instead
		bool run(SdlVideoDriver * videoDriver, const SdlTexture * source);
		//!The result of the last successful run(), 3x the source
		const SdlTexture * output() const { return targets[4]; }
		//!Lets go of the targets
		void release();

	private:
		SdlVideoDriver * driver;
		SdlTexture * targets[5];
		int width, height;
};
