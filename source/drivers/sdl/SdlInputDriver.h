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
#include "SdlInputAssign.h"
#include "../MousePointer.h"

//!SDL3 InputDriver: up to four gamepads, plus the keyboard, mouse and touch screen on channel 0.
//!
//!A gamepad is whatever SDL calls one, in SDL's standard layout, and is reported as the single
//!INPUT_HW_GAMEPAD profile. SDL's face buttons are named by position, so on a pad with other labels the
//!bottom button is still A: south is accept.
//!
//!A handheld's own controls (the ROG Ally, Legion Go and the like, and the Steam Deck: see SdlInputAssign.h)
//!are not a player. They ride on channel 0, merged with whichever external pad has it: buttons are
//!combined and each stick follows the one pushed further, so one mapping serves both. With no external pad
//!they are all there is, and drive player 1. External pads fill channels 0 to 3 in the order Steam (or SDL)
//!numbers them, and then keep their channel while they are connected: one that comes later takes the lowest
//!free channel, and nothing is renumbered during a game. The handheld is shown like the Wii U GamePad
//!(InputPadData::handheld), with the machine's battery.
//!
//!The keyboard is the INPUT_HW_KEYBOARD profile of channel 0. The mouse is the platform's MouseDriver
//!(SdlMouseDriver), reported on channel 0 by MousePointer as it is on the other platforms. A finger on a
//!screen that arrives as a mouse (Steam's Game Mode) is told apart here and treated as touch. The wheel
//!steps through the menus.
//!
//!Touch is kept out of the profiles: the primary finger is reported as a TouchPoint on channel 0, and
//!the InputController turns it into taps and drags. Under gamescope (Steam's Game Mode) a touch screen arrives
//!as mouse events rather than fingers, so a left button pressed with no pointer showing is taken as a finger.
//!
//!Rumble goes to the pad that was last used on the channel.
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
		static const int kHoverMoves = 2;      //!< mouse moves, with no button down, before it is a pointer rather than a touch

		struct Pad
		{
			SDL_Gamepad * gamepad = nullptr;
			SDL_JoystickID id = 0;
			uint32_t held = 0;          //!< buttons held at the last update, to see when the pad was last used
		};
		struct Finger
		{
			SDL_FingerID id = 0;
			float x = 0.0f, y = 0.0f;   //!< 0..1 across the screen
			bool down = false;
		};
		//!One pad's state for one frame, in libgui's terms
		struct Sample
		{
			uint32_t held = 0;
			float stickX = 0.0f, stickY = 0.0f, substickX = 0.0f, substickY = 0.0f;
			bool used = false;          //!< something was pressed or pushed this frame, or changed since the last
		};

		void openGamepad(SDL_JoystickID id);
		void closeGamepad(SDL_JoystickID id);
		void readPad(Pad & pad, Sample & out) const;
		SDL_Gamepad * rumbleTarget(int channel) const;
		void setVibration(int channel, bool on, float amplitude);
		void updateRumble(int channel);
		uint32_t readKeyboard() const;
		void updateHandheldPower();

		Pad pads[kChannels];         //!< external pads, by channel
		Pad handheld;                //!< the handheld's own controls, if any (they ride on channel 0)
		SdlInputAssign::ChannelAssigner<kChannels> assign;
		uint32_t channelHeld[kChannels];  //!< buttons held on each channel at the last update, to find the edges
		bool handheldLastUsed[kChannels]; //!< the handheld, not the external pad, was used last on this channel
		char boardVendor[64];        //!< the machine's DMI vendor ("Valve" on a Steam Deck), or empty
		bool machineHasBattery;
		uint32_t handheldBattery;    //!< the machine's battery, 0-100
		bool handheldCharging;
		uint64_t batteryCheckedMs;

		uint32_t keyboardHeld;       //!< keys held at the last update, to find the edges
		Finger fingers[kMaxTouches];
		TouchTracker touchTracker;

		MousePointer mousePointer;   //!< the mouse (see SdlMouseDriver) as INPUT_HW_USBMOUSE and a pointer
		bool mouseActive;            //!< a real mouse has moved since the last pad or key press
		float mouseX, mouseY;        //!< 0..1 across the window
		bool mouseLeft, mouseRight;
		int hoverMoves;              //!< mouse moves since the last button, counted towards kHoverMoves
		bool leftIsTouch;            //!< the left button went down with no pointer showing: it is a finger on the screen
		float wheelAccum;            //!< wheel movement not yet counted as a notch
		int wheelNotches;            //!< notches waiting to be sent as an Up (positive) or Down (negative) press
		uint32_t wheelHeld;          //!< the wheel's button held this frame
		bool fingerLifted;           //!< a finger-as-mouse left the screen since the last update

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
