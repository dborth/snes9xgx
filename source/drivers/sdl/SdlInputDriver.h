/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlInputDriver.h
 ***************************************************************************/
#pragma once
#include <SDL3/SDL.h>
#include "../InputDriver.h"
#include "../InputData.h"
#include "../InputTouch.h"
#include "../MousePointer.h"

//!SDL3 InputDriver: up to four gamepads, plus the keyboard, mouse and touch screen on channel 0.
//!
//!A gamepad is whatever SDL calls one, in SDL's standard layout, and is reported as the single
//!INPUT_HW_GAMEPAD profile. Pads take the channels in the order they are attached, and a channel
//!is free again when its pad is unplugged. SDL's face buttons are named by position, so on a
//!pad with other labels the bottom button is still A: south is accept.
//!
//!The keyboard is the INPUT_HW_KEYBOARD profile of channel 0. The mouse is the platform's MouseDriver
//!(SdlMouseDriver), reported on channel 0 by MousePointer as it is on the other platforms: its buttons are
//!the INPUT_HW_USBMOUSE profile, and it is a pointer while it is being used.
//!
//!Touch is kept out of the profiles: the primary finger is reported as a TouchPoint on channel 0, and
//!the InputController turns it into taps and drags.
//!
//!Rumble goes to the pad on the channel, as for the other platforms.
//!
//!Events are fed in by SdlPlatform::pumpEvents(), which owns SDL's event queue.
//!\ingroup grp_sdl
class SdlInputDriver : public InputDriver {
	public:
		SdlInputDriver();
		~SdlInputDriver() override;
		void init() override;
		void shutdown() override;
		void update() override;
		void setRumble(int channel, bool rumble) override;
		void setContinuousRumble(int channel, bool continuous);
		void pulse(int channel, Haptic kind, uint32_t sourceHw = INPUT_HW_MAX) override;
		void stopAllRumble() override;

		//!Takes one event from SDL's queue: gamepads coming and going, fingers, the mouse
		void handleEvent(const SDL_Event & event);
	private:
		static const int kChannels = 4;
		static const int kMaxTouches = 10;

		struct Pad
		{
			SDL_Gamepad * gamepad = nullptr;
			SDL_JoystickID id = 0;
			uint32_t held = 0;          //!< buttons held at the last update, to find the edges
		};
		struct Finger
		{
			SDL_FingerID id = 0;
			float x = 0.0f, y = 0.0f;   //!< 0..1 across the screen
			bool down = false;
		};

		void openGamepad(SDL_JoystickID id);
		void closeGamepad(SDL_JoystickID id);
		int  channelOf(SDL_JoystickID id) const;
		void setVibration(int channel, bool on, float amplitude);
		void updateRumble(int channel);
		uint32_t readKeyboard() const;

		Pad pads[kChannels];
		uint32_t keyboardHeld;       //!< keys held at the last update, to find the edges
		Finger fingers[kMaxTouches];
		TouchTracker touchTracker;

		MousePointer mousePointer;   //!< the mouse (see SdlMouseDriver) as INPUT_HW_USBMOUSE and a pointer

		bool vibLastOn[kChannels];
		bool rumbleRequest[kChannels];
		int menuRumbleFrames[kChannels];      // frames left in the current menu "tick" (0 = idle)
		int menuRumbleGapFrames[kChannels];   // frames left in the enforced silent gap after a tick
		bool continuousRumble[kChannels];
		int continuousRumbleCount[kChannels]; // consecutive frames the motor has been driven
		int silenceFrames[kChannels];         // frames left in the forced rest after a long continuous run
		bool tapPending[kChannels];
		int tapFrames[kChannels];             // frames left in the current tap pulse (0 = idle)
		int tapGapFrames[kChannels];          // frames left in the quiet gap after a tap pulse
};
