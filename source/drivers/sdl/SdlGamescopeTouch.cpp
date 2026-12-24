/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlGamescopeTouch.cpp
 ***************************************************************************/
#include <string.h>
#include "SdlGamescopeTouch.h"

// gamescope's touch modes: 0 hover, 1 left click (its default), 2 right, 3 middle, 4 passthrough
static const long kModeLeftClick = 1;
static const long kModePassthrough = 4;
// How often the mode is written, so that it is not long wrong after Steam writes its own
static const Uint64 kWriteIntervalMs = 250;
// XA_CARDINAL and PropModeReplace, from Xlib's headers
static const unsigned long kCardinal = 6;
static const int kReplace = 0;

void SdlGamescopeTouch::init(SDL_Window * target)
{
	const char * video = SDL_GetCurrentVideoDriver();
	if(!target || !video || strcmp(video, "x11") != 0)
		return;

	void * dpy = SDL_GetPointerProperty(SDL_GetWindowProperties(target), SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
	if(!dpy)
		return;

	x11 = SDL_LoadObject("libX11.so.6");
	if(!x11)
		return;

	InternAtomFn internAtom = reinterpret_cast<InternAtomFn>(SDL_LoadFunction(x11, "XInternAtom"));
	RootWindowFn rootWindow = reinterpret_cast<RootWindowFn>(SDL_LoadFunction(x11, "XDefaultRootWindow"));
	GetPropertyFn getProperty = reinterpret_cast<GetPropertyFn>(SDL_LoadFunction(x11, "XGetWindowProperty"));
	DisplayFn freeData = reinterpret_cast<DisplayFn>(SDL_LoadFunction(x11, "XFree"));
	changeProperty = reinterpret_cast<ChangePropertyFn>(SDL_LoadFunction(x11, "XChangeProperty"));
	flush = reinterpret_cast<DisplayFn>(SDL_LoadFunction(x11, "XFlush"));
	if(!internAtom || !rootWindow || !getProperty || !freeData || !changeProperty || !flush)
		return;

	root = rootWindow(dpy);
	atom = internAtom(dpy, "STEAM_TOUCH_CLICK_MODE", 0);

	// The mode there now, if any, to put back on the way out
	unsigned long type = 0, count = 0, remaining = 0;
	int format = 0;
	unsigned char * data = nullptr;
	const bool present = getProperty(dpy, root, atom, 0, 1, 0, kCardinal, &type, &format, &count, &remaining, &data) == 0
		&& type == kCardinal && format == 32 && count == 1 && data;
	previousMode = present ? *reinterpret_cast<long *>(data) : kModeLeftClick;
	if(data)
		freeData(data);

	// gamescope says so in the environment; failing that, Steam has already written the property
	const char * desktop = SDL_getenv("XDG_CURRENT_DESKTOP");
	if(!SDL_getenv("GAMESCOPE_WAYLAND_DISPLAY") && !(desktop && strcmp(desktop, "gamescope") == 0) && !present)
		return;

	window = target;
	display = dpy;
	nextWriteMs = 0;
}

void SdlGamescopeTouch::write(long mode)
{
	// Format 32 data is an array of long, whatever the size of long
	changeProperty(display, root, atom, kCardinal, 32, kReplace, reinterpret_cast<const unsigned char *>(&mode), 1);
	flush(display);
}

void SdlGamescopeTouch::update()
{
	// Without the focus the screen belongs to something else, which has its own idea of the mode
	if(!display || !(SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS))
		return;

	const Uint64 now = SDL_GetTicks();
	if(now < nextWriteMs)
		return;
	nextWriteMs = now + kWriteIntervalMs;

	write(kModePassthrough);
	written = true;
}

void SdlGamescopeTouch::shutdown()
{
	if(display && written)
		write(previousMode);
	display = nullptr;
	window = nullptr;
	written = false;
	if(x11)
	{
		SDL_UnloadObject(x11);
		x11 = nullptr;
	}
}
