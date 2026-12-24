/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * SdlMouseDriver.h
 ***************************************************************************/
#pragma once
#include <SDL3/SDL.h>
#include "../MouseDriver.h"

//! The mouse on Linux, through SDL3.
//!
//! SDL reports a mouse's motion in the window's own units, which on a 4K screen are a quarter of the
//! motion on a 1080p one. The events here are in units of the UI canvas instead (640x480), so that the
//! pointer a mouse drives crosses the screen at the same speed on every screen, and so does the SNES Mouse
//! a game reads: the part of a unit that does not make a whole count is kept for the next motion.
//!
//! SdlPlatform::pumpEvents() hands this the SDL events; poll() gives them out on the main thread.
//!\ingroup grp_sdl
class SdlMouseDriver : public MouseDriver
{
	public:
		void init() override;
		void shutdown() override;
		bool poll(MouseEvent & out) override;
		bool isConnected() const override;

		//! Takes one SDL event: motion, buttons and mice coming and going. Other events are ignored.
		void handleEvent(const SDL_Event & event);

		//! Forgets what is queued and any button held: those events turned out to be a finger on the screen
		void discard() { head = count = 0; buttons = 0; carryX = carryY = 0.0f; }
	private:
		static const int kMaxEvents = 256;   //!< a frame's worth with room to spare; the oldest are dropped if it fills up

		void push(int dx, int dy);

		MouseEvent queue[kMaxEvents];
		int head = 0, count = 0;
		uint8_t buttons = 0;                 //!< MouseButtons held
		float carryX = 0.0f, carryY = 0.0f;  //!< canvas units not yet reported
		bool initialized = false;
};
