/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * SdlMouseDriver.cpp
 ***************************************************************************/
#include <math.h>
#include "SdlMouseDriver.h"
#include "../Platform.h"

namespace
{
	// The design canvas the motion is scaled to. Its units are square and its width follows the screen,
	// so the height alone gives the scale for both axes
	const float kCanvasHeight = 480.0f;
}

void SdlMouseDriver::init()
{
	// The touch screen is the app's own business (see SdlInputDriver): without this the mouse would
	// also report every finger
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
	SDL_InitSubSystem(SDL_INIT_EVENTS);
	initialized = true;
	head = count = 0;
	buttons = 0;
	carryX = carryY = 0.0f;
	cursorSeen = false;
}

void SdlMouseDriver::shutdown()
{
	initialized = false;
	head = count = 0;
}

bool SdlMouseDriver::isConnected() const
{
	if (!initialized)
		return false;
	// A desktop always has a pointer to ask about; SDL says whether one is attached at all
	int mice = 0;
	SDL_MouseID * ids = SDL_GetMice(&mice);
	SDL_free(ids);
	return mice > 0;
}

void SdlMouseDriver::push(int dx, int dy)
{
	// When the queue is full the oldest event goes: the newest button state matters most
	if (count == kMaxEvents)
	{
		head = (head + 1) % kMaxEvents;
		count--;
	}
	MouseEvent & e = queue[(head + count) % kMaxEvents];
	e.dx = dx;
	e.dy = dy;
	e.buttons = buttons;
	count++;
}

void SdlMouseDriver::track(SDL_WindowID windowID, float px, float py)
{
	SDL_Window * window = SDL_GetWindowFromID(windowID);
	int w = 0, h = 0;
	if (!window || !SDL_GetWindowSize(window, &w, &h) || w <= 0 || h <= 0)
		return;
	cursorU = px / (float)w;
	cursorV = py / (float)h;
	cursorSeen = true;
}

bool SdlMouseDriver::getPosition(float & x, float & y) const
{
	if (!cursorSeen)
		return false;
	// Placed on the canvas when asked, so it follows a window that has since changed size
	platform->getVideo()->getView().toCanvas(cursorU, cursorV, x, y);
	return true;
}

void SdlMouseDriver::handleEvent(const SDL_Event & event)
{
	if (!initialized)
		return;

	switch (event.type)
	{
		case SDL_EVENT_MOUSE_MOTION:
		{
			if (event.motion.which == SDL_TOUCH_MOUSEID) // a finger is not a mouse
				return;
			SDL_Window * window = SDL_GetWindowFromID(event.motion.windowID);
			int w = 0, h = 0;
			if (!window || !SDL_GetWindowSize(window, &w, &h) || w <= 0 || h <= 0)
				return;

			track(event.motion.windowID, event.motion.x, event.motion.y);
			carryX += event.motion.xrel * (kCanvasHeight / (float)h);
			carryY += event.motion.yrel * (kCanvasHeight / (float)h);
			const int dx = (int)truncf(carryX);
			const int dy = (int)truncf(carryY);
			carryX -= (float)dx;
			carryY -= (float)dy;
			if (dx != 0 || dy != 0)
				push(dx, dy);
			break;
		}
		case SDL_EVENT_MOUSE_BUTTON_DOWN:
		case SDL_EVENT_MOUSE_BUTTON_UP:
		{
			if (event.button.which == SDL_TOUCH_MOUSEID)
				return;
			track(event.button.windowID, event.button.x, event.button.y);
			uint8_t bit = 0;
			if (event.button.button == SDL_BUTTON_LEFT)        bit = MOUSE_BTN_LEFT;
			else if (event.button.button == SDL_BUTTON_RIGHT)  bit = MOUSE_BTN_RIGHT;
			else if (event.button.button == SDL_BUTTON_MIDDLE) bit = MOUSE_BTN_MIDDLE;
			if (!bit)
				return;
			if (event.button.down)
				buttons |= bit;
			else
				buttons &= (uint8_t)~bit;
			push(0, 0);
			break;
		}
		default:
			break;
	}
}

bool SdlMouseDriver::poll(MouseEvent & out)
{
	if (!initialized || count == 0)
		return false;
	out = queue[head];
	head = (head + 1) % kMaxEvents;
	count--;
	return true;
}
