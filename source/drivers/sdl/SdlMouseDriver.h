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
//! The desktop has a cursor of its own (hidden, over the app's window), and the pointer goes where that
//! is: getPosition() gives it on the UI canvas. The events still carry the motion, which is what says the
//! mouse is in use. It is in canvas units rather than the window's own, so that it means the same on every
//! screen; the part of a unit that does not make a whole count is kept for the next motion.
//!
//! SdlPlatform::pumpEvents() hands this the SDL events; poll() gives them out on the main thread.
//!\ingroup grp_sdl
class SdlMouseDriver : public MouseDriver
{
	public:
		void init() override;
		void shutdown() override;
		bool poll(MouseEvent & out) override;
		bool getPosition(float & x, float & y) const override;
		bool isConnected() const override;

		//! Takes one SDL event: motion, buttons and mice coming and going. Other events are ignored.
		void handleEvent(const SDL_Event & event);
	private:
		static const int kMaxEvents = 256;   //!< a frame's worth with room to spare; the oldest are dropped if it fills up

		void push(int dx, int dy);
		//! Keeps the cursor's place, as fractions of the window it is over
		void track(SDL_WindowID windowID, float px, float py);

		MouseEvent queue[kMaxEvents];
		int head = 0, count = 0;
		uint8_t buttons = 0;                 //!< MouseButtons held
		float carryX = 0.0f, carryY = 0.0f;  //!< canvas units not yet reported
		float cursorU = 0.0f, cursorV = 0.0f; //!< the cursor, 0..1 across and down the window
		bool cursorSeen = false;             //!< an event has said where the cursor is
		bool initialized = false;
};
