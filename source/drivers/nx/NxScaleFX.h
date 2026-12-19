/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2026
 *
 * NxScaleFX.h
 *
 * Sp00kyFox's 5-pass ScaleFX (MIT) for the Switch (deko3d):
 *
 *   SRC (RGBA8) -> P0 metrics -> P1 strength -> P2 resolve -> P3 selectors
 *       -> P4 subpixel output (3x)
 ***************************************************************************/
#pragma once

struct NxTexture;
class NxVideoDriver;

//!Owns the offscreen targets of the ScaleFX passes. The caller draws output() to the screen.
//!\\ingroup grp_nx
class NxScaleFX
{
	public:
		NxScaleFX();
		~NxScaleFX();

		//!Records the five passes into the current frame.
		//!\\return false if the targets could not be allocated: draw the source instead
		bool run(NxVideoDriver * videoDriver, const NxTexture * source);
		//!The result of the last successful run(), 3x the source
		const NxTexture * output() const { return targets[4]; }
		//!Lets go of the targets
		void release();

	private:
		NxVideoDriver * driver;
		NxTexture * targets[5];
		int width, height;
};
