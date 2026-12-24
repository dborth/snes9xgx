/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlInputDriver.cpp
 ***************************************************************************/
#include "SdlInputDriver.h"
#include "SdlPlatform.h"
#include "SdlMouseDriver.h"
#include "../InputController.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

// SDL reports sticks as signed 16 bit
static const float kStickMax = 32767.0f;
// How far a trigger is pulled before it counts as a button
static const float kTriggerPress = 0.5f;

static inline float clampf(float v, float lo, float hi) {
	return (v < lo) ? lo : (v > hi) ? hi : v;
}

// An SDL gamepad's buttons in libgui's. Face buttons are named by position (south is A), and the
// triggers, which SDL reports as axes, are read separately
static uint32_t MapGamepad(SDL_Gamepad * pad) {
	uint32_t mask = INPUT_BTN_NONE;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH))          mask |= INPUT_BTN_A;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_EAST))           mask |= INPUT_BTN_B;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_WEST))           mask |= INPUT_BTN_X;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_NORTH))          mask |= INPUT_BTN_Y;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP))        mask |= INPUT_BTN_UP;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN))      mask |= INPUT_BTN_DOWN;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT))      mask |= INPUT_BTN_LEFT;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT))     mask |= INPUT_BTN_RIGHT;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_START))          mask |= INPUT_BTN_PLUS;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_BACK))           mask |= INPUT_BTN_MINUS;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_GUIDE))          mask |= INPUT_BTN_HOME;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER))  mask |= INPUT_TRIGGER_L;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) mask |= INPUT_TRIGGER_R;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_LEFT_STICK))     mask |= INPUT_THUMB_L;
	if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_RIGHT_STICK))    mask |= INPUT_THUMB_R;
	return mask;
}

static float ReadAxis(SDL_Gamepad * pad, SDL_GamepadAxis axis) {
	return clampf(SDL_GetGamepadAxis(pad, axis) / kStickMax, -1.0f, 1.0f);
}

// How far a stick is pushed for the pad to count as in use
static const float kStickUsed = 0.5f;
// Touch id of a left mouse button taken as a finger; no finger has this one
static const int32_t kMouseTouchId = 0x7FFFFFF0;
// How often the handheld's battery is read, which reads files
static const uint64_t kBatteryIntervalMs = 1000;

// The machine's DMI vendor ("Valve" on a Steam Deck), empty if the system does not say
static void ReadBoardVendor(char * out, size_t size) {
	out[0] = '\0';
	FILE * f = fopen("/sys/class/dmi/id/sys_vendor", "r");
	if (!f)
		return;
	if (fgets(out, (int)size, f)) {
		size_t n = strlen(out);
		while (n > 0 && (out[n - 1] == '\n' || out[n - 1] == '\r' || out[n - 1] == ' '))
			out[--n] = '\0';
	}
	fclose(f);
}

SdlInputDriver::SdlInputDriver()
	: machineHasBattery(false), handheldBattery(0), handheldCharging(false), batteryCheckedMs(0),
	  keyboardHeld(0), mouseActive(false), mouseX(0.0f), mouseY(0.0f),
	  mouseLeft(false), mouseRight(false), hoverMoves(0), leftIsTouch(false), wheelAccum(0.0f), wheelNotches(0), wheelHeld(0), fingerLifted(false)
{
	boardVendor[0] = '\0';
	for (int i = 0; i < kChannels; i++) {
		channelHeld[i] = 0;
		handheldLastUsed[i] = false;
		vibLastOn[i] = false;
		rumbleRequest[i] = false;
		menuRumbleFrames[i] = 0;
		menuRumbleGapFrames[i] = 0;
		continuousRumble[i] = false;
		continuousRumbleCount[i] = 0;
		silenceFrames[i] = 0;
		tapPending[i] = false;
		tapFrames[i] = 0;
		tapGapFrames[i] = 0;
	}
}

SdlInputDriver::~SdlInputDriver() {}

void SdlInputDriver::init() {
	// The touch screen is the app's own business: without this SDL also turns every touch into mouse
	// events, and the pointer would follow a finger that the gesture layer is already reading
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
	SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");

	SDL_InitSubSystem(SDL_INIT_GAMEPAD);
	SDL_InitSubSystem(SDL_INIT_EVENTS);

	// What decides whether a pad is the handheld's own (see SdlInputAssign.h)
	ReadBoardVendor(boardVendor, sizeof(boardVendor));
	const SDL_PowerState power = SDL_GetPowerInfo(nullptr, nullptr);
	machineHasBattery = (power == SDL_POWERSTATE_ON_BATTERY || power == SDL_POWERSTATE_CHARGING || power == SDL_POWERSTATE_CHARGED);

	// Pads that are plugged in already, in the order Steam numbers them (the player index SDL gets from
	// Steam's slots), or as SDL lists them. SDL also queues an event for each, and openGamepad() ignores one it has
	int count = 0;
	SDL_JoystickID * ids = SDL_GetGamepads(&count);
	if (ids) {
		std::vector<SDL_JoystickID> order(ids, ids + count);
		SDL_free(ids);
		std::stable_sort(order.begin(), order.end(), [](SDL_JoystickID a, SDL_JoystickID b) {
			int pa = SDL_GetGamepadPlayerIndexForID(a), pb = SDL_GetGamepadPlayerIndexForID(b);
			if (pa < 0) pa = 0x7FFFFFFF;	// a pad with no player number goes after the ones that have
			if (pb < 0) pb = 0x7FFFFFFF;
			return pa < pb;
		});
		for (size_t i = 0; i < order.size(); i++)
			openGamepad(order[i]);
	}
	updateHandheldPower();
	InitUserInputControllers();
}

void SdlInputDriver::shutdown() {
	stopAllRumble();
	for (int i = 0; i < kChannels; i++) {
		if (pads[i].gamepad)
			SDL_CloseGamepad(pads[i].gamepad);
		pads[i] = Pad();
	}
	if (handheld.gamepad)
		SDL_CloseGamepad(handheld.gamepad);
	handheld = Pad();
	assign.clear();
	SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

void SdlInputDriver::openGamepad(SDL_JoystickID id) {
	if (assign.channelOfExternal(id) >= 0 || assign.isHandheld(id))
		return;

	// Under Steam Input, SDL reports the vendor and product of the device behind Steam's virtual pad
	const bool own = SdlInputAssign::IsHandheld(SDL_GetGamepadVendorForID(id), SDL_GetGamepadProductForID(id),
		boardVendor[0] ? boardVendor : nullptr, machineHasBattery);
	if (own && assign.setHandheld(id)) {
		SDL_Gamepad * gamepad = SDL_OpenGamepad(id);
		if (!gamepad) {
			assign.removeHandheld(id);
			return;
		}
		handheld.gamepad = gamepad;
		handheld.id = id;
		handheld.held = 0;
		handheldLastUsed[0] = false;
		return;
	}

	// An external pad takes the lowest free channel and keeps it while it is connected. With all
	// four taken it stays unused until one is free and it is plugged in again
	const int channel = assign.addExternal(id);
	if (channel < 0)
		return;
	SDL_Gamepad * gamepad = SDL_OpenGamepad(id);
	if (!gamepad) {
		assign.removeExternal(id);
		return;
	}
	pads[channel].gamepad = gamepad;
	pads[channel].id = id;
	pads[channel].held = 0;
	handheldLastUsed[channel] = false;
}

void SdlInputDriver::closeGamepad(SDL_JoystickID id) {
	if (assign.removeHandheld(id)) {
		SDL_CloseGamepad(handheld.gamepad);
		handheld = Pad();
		handheldLastUsed[0] = false;
		vibLastOn[0] = false;
		return;
	}
	const int channel = assign.removeExternal(id);
	if (channel < 0)
		return;
	SDL_CloseGamepad(pads[channel].gamepad);
	pads[channel] = Pad();
	handheldLastUsed[channel] = (channel == 0 && handheld.gamepad);
	vibLastOn[channel] = false;
}

void SdlInputDriver::handleEvent(const SDL_Event & event) {
	switch (event.type) {
		case SDL_EVENT_GAMEPAD_ADDED:
			openGamepad(event.gdevice.which);
			break;
		case SDL_EVENT_GAMEPAD_REMOVED:
			closeGamepad(event.gdevice.which);
			break;

		case SDL_EVENT_FINGER_DOWN:
		case SDL_EVENT_FINGER_MOTION: {
			Finger * slot = nullptr;
			for (int i = 0; i < kMaxTouches; i++)
				if (fingers[i].down && fingers[i].id == event.tfinger.fingerID) { slot = &fingers[i]; break; }
			if (!slot)
				for (int i = 0; i < kMaxTouches; i++)
					if (!fingers[i].down) { slot = &fingers[i]; break; }
			if (slot) {
				slot->id = event.tfinger.fingerID;
				slot->x = event.tfinger.x;
				slot->y = event.tfinger.y;
				slot->down = true;
			}
			break;
		}
		case SDL_EVENT_FINGER_UP:
		case SDL_EVENT_FINGER_CANCELED:
			for (int i = 0; i < kMaxTouches; i++)
				if (fingers[i].down && fingers[i].id == event.tfinger.fingerID)
					fingers[i].down = false;
			break;

		case SDL_EVENT_MOUSE_MOTION:
		case SDL_EVENT_MOUSE_BUTTON_DOWN:
		case SDL_EVENT_MOUSE_BUTTON_UP: {
			const bool motion = (event.type == SDL_EVENT_MOUSE_MOTION);
			if (!motion) {
				const bool down = event.button.down;
				if (event.button.button == SDL_BUTTON_LEFT) {
					// A finger on a screen that SDL hands over as a mouse (Steam's Game Mode) puts the pointer down
					// where it touches, with no moving about first. A mouse that has been moved is not a finger.
					if (down && !mouseLeft)
						leftIsTouch = !mouseActive;
					if (!down && leftIsTouch) {
						fingerLifted = true;
						// Lifted: no pointer stays behind where it touched
						mouseActive = false;
						hoverMoves = 0;
					}
					mouseLeft = down;
					if (!down)
						leftIsTouch = false;
				}
				if (event.button.button == SDL_BUTTON_RIGHT) mouseRight = down;
			}
			SDL_Window * window = SDL_GetWindowFromID(motion ? event.motion.windowID : event.button.windowID);
			int w = 0, h = 0;
			if (window && SDL_GetWindowSize(window, &w, &h) && w > 0 && h > 0) {
				mouseX = (motion ? event.motion.x : event.button.x) / (float)w;
				mouseY = (motion ? event.motion.y : event.button.y) / (float)h;
			}
			// Moving with no button down is what makes it a pointer: a touch gives one jump, a mouse keeps moving
			if (motion && !mouseLeft && !mouseRight && ++hoverMoves >= kHoverMoves)
				mouseActive = true;
			break;
		}
		case SDL_EVENT_MOUSE_WHEEL:
			// Up the wheel is up the menu. Counted in whole notches, a few at most
			wheelAccum += (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) ? -event.wheel.y : event.wheel.y;
			while (wheelAccum >= 1.0f)  { wheelAccum -= 1.0f; if (wheelNotches < 8)  wheelNotches++; }
			while (wheelAccum <= -1.0f) { wheelAccum += 1.0f; if (wheelNotches > -8) wheelNotches--; }
			break;
		default:
			break;
	}
}

uint32_t SdlInputDriver::readKeyboard() const {
	int count = 0;
	const bool * keys = SDL_GetKeyboardState(&count);
	if (!keys)
		return INPUT_BTN_NONE;
	auto down = [&](SDL_Scancode code) { return (int)code < count && keys[code]; };
	uint32_t mask = INPUT_BTN_NONE;
	if (down(SDL_SCANCODE_UP))     mask |= INPUT_BTN_UP;
	if (down(SDL_SCANCODE_DOWN))   mask |= INPUT_BTN_DOWN;
	if (down(SDL_SCANCODE_LEFT))   mask |= INPUT_BTN_LEFT;
	if (down(SDL_SCANCODE_RIGHT))  mask |= INPUT_BTN_RIGHT;
	if (down(SDL_SCANCODE_RETURN) || down(SDL_SCANCODE_KP_ENTER) || down(SDL_SCANCODE_SPACE)) mask |= INPUT_BTN_A;
	if (down(SDL_SCANCODE_BACKSPACE)) mask |= INPUT_BTN_B;
	// Esc is "back", and is also reported as itself so a game can use it to open its menu
	if (down(SDL_SCANCODE_ESCAPE)) mask |= INPUT_BTN_B | INPUT_BTN_ESCAPE;
	if (down(SDL_SCANCODE_F1))     mask |= INPUT_BTN_HOME;
	if (down(SDL_SCANCODE_X))      mask |= INPUT_BTN_X;
	if (down(SDL_SCANCODE_Y))      mask |= INPUT_BTN_Y;
	if (down(SDL_SCANCODE_Q))      mask |= INPUT_TRIGGER_L;
	if (down(SDL_SCANCODE_E))      mask |= INPUT_TRIGGER_R;
	if (down(SDL_SCANCODE_Z))      mask |= INPUT_TRIGGER_ZL;
	if (down(SDL_SCANCODE_C))      mask |= INPUT_TRIGGER_ZR;
	if (down(SDL_SCANCODE_TAB))    mask |= INPUT_BTN_PLUS;
	if (down(SDL_SCANCODE_LSHIFT) || down(SDL_SCANCODE_RSHIFT)) mask |= INPUT_BTN_MINUS;
	return mask;
}

// One pad's buttons and sticks for this frame. `used` is set when it was pressed, pushed or let go of
void SdlInputDriver::readPad(Pad & pad, Sample & out) const {
	SDL_Gamepad * gamepad = pad.gamepad;
	uint32_t held = MapGamepad(gamepad);
	const float triggerL = clampf(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) / kStickMax, 0.0f, 1.0f);
	const float triggerR = clampf(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) / kStickMax, 0.0f, 1.0f);
	if (triggerL > kTriggerPress) held |= INPUT_TRIGGER_ZL;
	if (triggerR > kTriggerPress) held |= INPUT_TRIGGER_ZR;

	out.held = held;
	// SDL's sticks have +Y pointing down; libgui's point up
	out.stickX = ReadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX);
	out.stickY = -ReadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY);
	out.substickX = ReadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTX);
	out.substickY = -ReadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTY);
	out.used = (held != pad.held) ||
		std::fabs(out.stickX) > kStickUsed || std::fabs(out.stickY) > kStickUsed ||
		std::fabs(out.substickX) > kStickUsed || std::fabs(out.substickY) > kStickUsed;
}

// The pad a channel's rumble goes to: the external pad, unless the handheld's own controls were used last
SDL_Gamepad * SdlInputDriver::rumbleTarget(int channel) const {
	SDL_Gamepad * external = pads[channel].gamepad;
	SDL_Gamepad * own = (channel == 0) ? handheld.gamepad : nullptr;
	if (external && own)
		return handheldLastUsed[channel] ? own : external;
	return external ? external : own;
}

// The handheld's battery is the machine's. SDL says nothing about the battery of a pad that Steam presents, and a
// docked handheld is charging, which is what the plugged-in look is for
void SdlInputDriver::updateHandheldPower() {
	const uint64_t now = SDL_GetTicks();
	if (batteryCheckedMs != 0 && now - batteryCheckedMs < kBatteryIntervalMs)
		return;
	batteryCheckedMs = now ? now : 1;
	int percent = -1;
	const SDL_PowerState power = SDL_GetPowerInfo(nullptr, &percent);
	handheldCharging = (power == SDL_POWERSTATE_CHARGING || power == SDL_POWERSTATE_CHARGED);
	if (power == SDL_POWERSTATE_CHARGED)
		percent = 100;
	handheldBattery = (percent < 0) ? 0 : (percent > 100 ? 100 : (uint32_t)percent);
}

void SdlInputDriver::setRumble(int channel, bool rumble) {
	if (channel >= 0 && channel < kChannels && rumble)
		rumbleRequest[channel] = true;
}

void SdlInputDriver::setContinuousRumble(int channel, bool continuous) {
	if (channel >= 0 && channel < kChannels)
		continuousRumble[channel] = continuous;
}

void SdlInputDriver::pulse(int channel, Haptic kind, uint32_t) {
	if (kind == Haptic::Tap) {
		if (channel >= 0 && channel < kChannels)
			tapPending[channel] = true;
	} else {
		setRumble(channel, true);
	}
}

void SdlInputDriver::setVibration(int channel, bool on, float amplitude) {
	SDL_Gamepad * target = rumbleTarget(channel);
	if (!target || (!on && !vibLastOn[channel]))
		return;
	if (on) {
		const uint16_t strength = (uint16_t)(clampf(amplitude, 0.0f, 1.0f) * 65535.0f);
		// A short duration, renewed every frame while it is wanted: if the app stops calling,
		// the motor stops by itself
		SDL_RumbleGamepad(target, strength, strength, 100);
	} else {
		// Either pad may have been the one running when the other was used
		if (pads[channel].gamepad)
			SDL_RumbleGamepad(pads[channel].gamepad, 0, 0, 0);
		if (channel == 0 && handheld.gamepad)
			SDL_RumbleGamepad(handheld.gamepad, 0, 0, 0);
	}
	vibLastOn[channel] = on;
}

void SdlInputDriver::stopAllRumble() {
	for (int i = 0; i < kChannels; i++) {
		rumbleRequest[i] = false;
		menuRumbleFrames[i] = 0;
		menuRumbleGapFrames[i] = 0;
		continuousRumble[i] = false;
		continuousRumbleCount[i] = 0;
		silenceFrames[i] = 0;
		tapPending[i] = false;
		tapFrames[i] = 0;
		tapGapFrames[i] = 0;
		vibLastOn[i] = true; // forces the stop to be sent even if we think it is already off
		setVibration(i, false, 0.0f);
	}
}

// Menu (hover) rumble, touch taps and force feedback, as the other drivers do them: a short tick
// with an enforced silent gap afterward, and a cap on how long the motor runs unbroken
void SdlInputDriver::updateRumble(int i) {
	static constexpr int kMenuRumbleOnFrames = 2;   // ~33ms motor-on burst
	static constexpr int kMenuRumbleGapFrames = 6;  // ~100ms enforced silence after a tick
	if (rumbleRequest[i]) {
		rumbleRequest[i] = false;
		if (menuRumbleFrames[i] == 0 && menuRumbleGapFrames[i] == 0)
			menuRumbleFrames[i] = kMenuRumbleOnFrames;
	}
	const bool menuWantRumble = menuRumbleFrames[i] > 0;
	if (menuRumbleFrames[i] > 0) {
		menuRumbleFrames[i]--;
		if (menuRumbleFrames[i] == 0) menuRumbleGapFrames[i] = kMenuRumbleGapFrames;
	} else if (menuRumbleGapFrames[i] > 0) {
		menuRumbleGapFrames[i]--;
	}
	const bool wantRumble = menuWantRumble || continuousRumble[i];

	// A recognized touch tap: the lightest pulse, one frame, with its own short gap
	static constexpr int kTapOnFrames = 1;
	static constexpr int kTapGapFrames = 3;
	static constexpr float kTapAmplitude = 0.2f;
	if (tapPending[i]) {
		tapPending[i] = false;
		if (tapFrames[i] == 0 && tapGapFrames[i] == 0)
			tapFrames[i] = kTapOnFrames;
	}
	const bool tapWant = tapFrames[i] > 0;
	if (tapFrames[i] > 0) {
		tapFrames[i]--;
		if (tapFrames[i] == 0) tapGapFrames[i] = kTapGapFrames;
	} else if (tapGapFrames[i] > 0) {
		tapGapFrames[i]--;
	}

	bool motorOn = false;
	// Never drive the motor for more than ~70 consecutive frames; force a short rest first
	if (silenceFrames[i] > 0) {
		silenceFrames[i]--;
		continuousRumbleCount[i] = 0;
	} else if ((wantRumble || tapWant) && isRumbleEnabled()) {
		if (++continuousRumbleCount[i] > 70) {
			silenceFrames[i] = 5;
			continuousRumbleCount[i] = 0;
		} else {
			motorOn = true;
		}
	} else {
		continuousRumbleCount[i] = 0;
	}

	// A light tap for menu ticks, lighter still for a touch tap, full strength for real force feedback
	setVibration(i, motorOn, continuousRumble[i] ? 1.0f : menuWantRumble ? 0.4f : kTapAmplitude);
}

void SdlInputDriver::update() {
	// Make sure this frame's events are in before the state is read, even if the app never asks
	// the platform for its system event
	static_cast<SdlPlatform *>(platform)->pumpEvents();

	const float deltaTime = platform->getVideo()->getDeltaTime();
	updateHandheldPower();

	// Touch belongs to channel 0. Every contact goes to the tracker, which follows the first finger.
	// With no finger down, a mouse button that is really a finger (see handleEvent) counts as one
	TouchSample samples[kMaxTouches + 1];
	int sampleCount = 0;
	for (int k = 0; k < kMaxTouches; k++) {
		if (!fingers[k].down)
			continue;
		TouchSample & s = samples[sampleCount++];
		s.id = (int32_t)(fingers[k].id & 0x7FFFFFFF);
		TouchMapToCanvas(fingers[k].x, fingers[k].y, 1.0f, 1.0f, platform->getVideo()->getView(), s.x, s.y);
	}
	const bool mouseIsFinger = (sampleCount == 0 && mouseLeft && leftIsTouch);
	if (mouseIsFinger) {
		TouchSample & s = samples[sampleCount++];
		s.id = kMouseTouchId;
		TouchMapToCanvas(mouseX, mouseY, 1.0f, 1.0f, platform->getVideo()->getView(), s.x, s.y);
	}
	const TouchPoint touchPoint = touchTracker.update(samples, sampleCount);

	// Keyboard keys held, as one profile on channel 0
	const uint32_t keyboardNow = readKeyboard();
	const uint32_t keyboardDown = keyboardNow & ~keyboardHeld;
	const uint32_t keyboardUp = keyboardHeld & ~keyboardNow;
	keyboardHeld = keyboardNow;

	// A finger handed over as a mouse is a touch and nothing else: what the mouse driver queued for it must not
	// also move or click the mouse pointer, which a game reads as the SNES Mouse
	const bool fingerIsMouse = leftIsTouch || fingerLifted;
	fingerLifted = false;
	if (fingerIsMouse)
		static_cast<SdlMouseDriver *>(platform->getMouse())->discard();

	// The wheel steps through a menu one notch at a time, with a frame between notches so each is a press of its own.
	// It goes to the menus only: a game cannot map it
	uint32_t wheelNow = 0;
	if (wheelHeld == 0) {
		if (wheelNotches > 0)      { wheelNow = INPUT_BTN_UP;   wheelNotches--; }
		else if (wheelNotches < 0) { wheelNow = INPUT_BTN_DOWN; wheelNotches++; }
	}
	const uint32_t wheelDown = wheelNow & ~wheelHeld;
	const uint32_t wheelUp = wheelHeld & ~wheelNow;
	wheelHeld = wheelNow;
	if (wheelNow != 0)
		mouseActive = false;

	for (int i = 0; i < kChannels; i++) {
		InputPadData padData;
		Sample external, own;
		const bool haveExternal = (pads[i].gamepad != nullptr);
		const bool haveOwn = (i == 0 && handheld.gamepad != nullptr);

		if (haveExternal) readPad(pads[i], external);
		if (haveOwn)      readPad(handheld, own);

		if (haveExternal || haveOwn) {
			const uint32_t hw = INPUT_HW_GAMEPAD;
			padData.hw_connected[hw] = true;

			// One mapping serves both: buttons are combined, and each stick follows the one pushed further
			const uint32_t held = external.held | own.held;
			auto larger = [](float a, float b) { return std::fabs(b) > std::fabs(a) ? b : a; };
			padData.hw_buttons_h[hw] = held;
			padData.hw_buttons_d[hw] = held & ~channelHeld[i];
			padData.hw_buttons_r[hw] = channelHeld[i] & ~held;
			channelHeld[i] = held;
			padData.hw_stickX[hw] = larger(external.stickX, own.stickX);
			padData.hw_stickY[hw] = larger(external.stickY, own.stickY);
			padData.hw_substickX[hw] = larger(external.substickX, own.substickX);
			padData.hw_substickY[hw] = larger(external.substickY, own.substickY);

			// Rumble goes to whichever was used last
			if (haveExternal && haveOwn) {
				if (own.used) handheldLastUsed[i] = true;
				if (external.used) handheldLastUsed[i] = false;
			} else {
				handheldLastUsed[i] = !haveExternal;
			}
			if (haveExternal) pads[i].held = external.held;
			if (haveOwn)      handheld.held = own.held;

			if (haveExternal) {
				// The external pad's own battery, if it says (a wired pad does not: level 0 is no information)
				int battery = -1;
				const SDL_PowerState power = SDL_GetGamepadPowerInfo(pads[i].gamepad, &battery);
				if (power == SDL_POWERSTATE_CHARGED) battery = 100;
				padData.hw_battery_level[hw] = battery >= 0 ? (uint32_t)battery : 0u;
				padData.hw_charging[hw] = (power == SDL_POWERSTATE_CHARGING);
				padData.external_pad = true;
			}
			if (haveOwn) {
				padData.handheld = true;
				padData.handheld_battery_level = handheldBattery;
				padData.handheld_charging = handheldCharging;
			}

			// After a pad is used, a click with no movement before it is a finger again
			if (padData.hw_buttons_d[hw] != 0 && i == 0)
				mouseActive = false;
		} else {
			channelHeld[i] = 0;
		}

		if (i == 0) {
			const uint32_t hw = INPUT_HW_KEYBOARD;
			padData.hw_connected[hw] = true;
			padData.hw_buttons_h[hw] = keyboardNow;
			padData.hw_buttons_d[hw] = keyboardDown;
			padData.hw_buttons_r[hw] = keyboardUp;
			// After a key, a click with no movement before it is a finger again
			if (keyboardDown != 0)
				mouseActive = false;
		}

		// The mouse, on channel 0: its buttons as their own profile, and the pointer while it is being used
		if (i == 0 && !fingerIsMouse)
			mousePointer.apply(platform->getMouse(), deltaTime, platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight(), padData);

		controller[i]->setSideways(false);

		// Merge the aggregate state: for each stick value the profile with the largest magnitude wins
		for (uint32_t hw = 0; hw < INPUT_HW_MAX; hw++) {
			if (!padData.hw_connected[hw]) continue;
			padData.buttons_d |= padData.hw_buttons_d[hw];
			padData.buttons_h |= padData.hw_buttons_h[hw];
			padData.buttons_r |= padData.hw_buttons_r[hw];
			if (std::abs(padData.hw_stickX[hw]) > std::abs(padData.stickX))          padData.stickX = padData.hw_stickX[hw];
			if (std::abs(padData.hw_stickY[hw]) > std::abs(padData.stickY))          padData.stickY = padData.hw_stickY[hw];
			if (std::abs(padData.hw_substickX[hw]) > std::abs(padData.substickX))    padData.substickX = padData.hw_substickX[hw];
			if (std::abs(padData.hw_substickY[hw]) > std::abs(padData.substickY))    padData.substickY = padData.hw_substickY[hw];
			padData.battery_level = padData.hw_battery_level[hw] > padData.battery_level ? padData.hw_battery_level[hw] : padData.battery_level;
		}
		if (i == 0) {
			padData.buttons_d |= wheelDown;
			padData.buttons_h |= wheelNow;
			padData.buttons_r |= wheelUp;
		}

		// Touch belongs to channel 0 and stays out of the hardware profiles
		if (i == 0 && touchPoint.phase != TouchPhase::None) {
			padData.touchCount = 1;
			padData.touch[0] = touchPoint;
		}

		controller[i]->update(padData, deltaTime);
		updateRumble(i);
	}
}
