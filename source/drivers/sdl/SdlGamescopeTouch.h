/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlGamescopeTouch.h
 ***************************************************************************/
#pragma once
#include <SDL3/SDL.h>

//!Real touch under gamescope (Steam's Game Mode). Left alone, gamescope turns a finger into a left
//!mouse click, and the app never sees a touch. The root window property STEAM_TOUCH_CLICK_MODE picks
//!what it does with one, and "passthrough" sends the touches themselves, which SDL reports as fingers.
//!
//!Steam writes the property again when the focus changes, and possibly on another of gamescope's X
//!servers, where it cannot be seen from here: so it is written over and over while the window has the
//!focus. Anywhere else (a desktop session, Wayland) nothing is done. libX11 is loaded at run time.
//!\ingroup grp_sdl
class SdlGamescopeTouch {
	public:
		//!\param window the app's window; does nothing unless it is an X11 window under gamescope
		void init(SDL_Window * window);
		//!Call once a frame, on the thread that pumps SDL's events
		void update();
		//!Writes the property at the next update(), for when the window gets the focus back
		void refresh() { nextWriteMs = 0; }
		//!Puts back the mode found at init(). Call before the window is destroyed
		void shutdown();
	private:
		void write(long mode);

		typedef unsigned long (*InternAtomFn)(void *, const char *, int);
		typedef unsigned long (*RootWindowFn)(void *);
		typedef int (*ChangePropertyFn)(void *, unsigned long, unsigned long, unsigned long, int, int, const unsigned char *, int);
		typedef int (*GetPropertyFn)(void *, unsigned long, unsigned long, long, long, int, unsigned long,
			unsigned long *, int *, unsigned long *, unsigned long *, unsigned char **);
		typedef int (*DisplayFn)(void *);

		SDL_Window * window = nullptr;
		SDL_SharedObject * x11 = nullptr;
		void * display = nullptr;
		unsigned long root = 0;
		unsigned long atom = 0;
		ChangePropertyFn changeProperty = nullptr;
		DisplayFn flush = nullptr;
		long previousMode = 0;
		bool written = false;
		Uint64 nextWriteMs = 0;
};
