/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlInputDriver.cpp
 ***************************************************************************/
#include "SdlInputDriver.h"
#include "SdlPlatform.h"
#include "../InputController.h"
#include <cmath>
#include <cstring>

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

SdlInputDriver::SdlInputDriver()
	: keyboardHeld(0)
{
	for (int i = 0; i < kChannels; i++) {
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

	// Pads that are plugged in already. SDL also queues an event for each, and openGamepad() ignores one it has
	int count = 0;
	SDL_JoystickID * ids = SDL_GetGamepads(&count);
	if (ids) {
		for (int i = 0; i < count; i++)
			openGamepad(ids[i]);
		SDL_free(ids);
	}
	InitUserInputControllers();
}

void SdlInputDriver::shutdown() {
	stopAllRumble();
	for (int i = 0; i < kChannels; i++) {
		if (pads[i].gamepad)
			SDL_CloseGamepad(pads[i].gamepad);
		pads[i] = Pad();
	}
	SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

int SdlInputDriver::channelOf(SDL_JoystickID id) const {
	for (int i = 0; i < kChannels; i++)
		if (pads[i].gamepad && pads[i].id == id)
			return i;
	return -1;
}

void SdlInputDriver::openGamepad(SDL_JoystickID id) {
	if (channelOf(id) >= 0)
		return;
	for (int i = 0; i < kChannels; i++) {
		if (pads[i].gamepad)
			continue;
		SDL_Gamepad * gamepad = SDL_OpenGamepad(id);
		if (!gamepad)
			return;
		pads[i].gamepad = gamepad;
		pads[i].id = id;
		pads[i].held = 0;
		return;
	}
	// All four channels are taken: this pad stays unused until one is free and it is plugged in again
}

void SdlInputDriver::closeGamepad(SDL_JoystickID id) {
	const int channel = channelOf(id);
	if (channel < 0)
		return;
	SDL_CloseGamepad(pads[channel].gamepad);
	pads[channel] = Pad();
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
	if (down(SDL_SCANCODE_ESCAPE) || down(SDL_SCANCODE_BACKSPACE)) mask |= INPUT_BTN_B;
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
	if (!pads[channel].gamepad || (!on && !vibLastOn[channel]))
		return;
	if (on) {
		const uint16_t strength = (uint16_t)(clampf(amplitude, 0.0f, 1.0f) * 65535.0f);
		// A short duration, renewed every frame while it is wanted: if the app stops calling,
		// the motor stops by itself
		SDL_RumbleGamepad(pads[channel].gamepad, strength, strength, 100);
	} else {
		SDL_RumbleGamepad(pads[channel].gamepad, 0, 0, 0);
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

	// Touch belongs to channel 0. Every contact goes to the tracker, which follows the first finger
	TouchSample samples[kMaxTouches];
	int sampleCount = 0;
	for (int k = 0; k < kMaxTouches; k++) {
		if (!fingers[k].down)
			continue;
		TouchSample & s = samples[sampleCount++];
		s.id = (int32_t)(fingers[k].id & 0x7FFFFFFF);
		TouchMapToCanvas(fingers[k].x, fingers[k].y, 1.0f, 1.0f, platform->getVideo()->getView(), s.x, s.y);
	}
	const TouchPoint touchPoint = touchTracker.update(samples, sampleCount);

	// Keyboard keys held, as one profile on channel 0
	const uint32_t keysNow = readKeyboard();
	const uint32_t keyboardNow = keysNow;
	const uint32_t keyboardDown = keyboardNow & ~keyboardHeld;
	const uint32_t keyboardUp = keyboardHeld & ~keyboardNow;
	keyboardHeld = keyboardNow;

	for (int i = 0; i < kChannels; i++) {
		InputPadData padData;
		SDL_Gamepad * gamepad = pads[i].gamepad;

		if (gamepad) {
			const uint32_t hw = INPUT_HW_GAMEPAD;
			padData.hw_connected[hw] = true;

			float percent = 0.0f;
			int battery = -1;
			const SDL_PowerState power = SDL_GetGamepadPowerInfo(gamepad, &battery);
			if (power == SDL_POWERSTATE_CHARGED) battery = 100;
			if (battery >= 0) percent = (float)battery;
			padData.hw_battery_level[hw] = (uint32_t)percent;
			padData.hw_charging[hw] = (power == SDL_POWERSTATE_CHARGING);

			const float triggerL = clampf(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) / kStickMax, 0.0f, 1.0f);
			const float triggerR = clampf(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) / kStickMax, 0.0f, 1.0f);
			uint32_t held = MapGamepad(gamepad);
			if (triggerL > kTriggerPress) held |= INPUT_TRIGGER_ZL;
			if (triggerR > kTriggerPress) held |= INPUT_TRIGGER_ZR;

			padData.hw_buttons_h[hw] = held;
			padData.hw_buttons_d[hw] = held & ~pads[i].held;
			padData.hw_buttons_r[hw] = pads[i].held & ~held;
			pads[i].held = held;

			// SDL's sticks have +Y pointing down; libgui's point up
			padData.hw_stickX[hw] = ReadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX);
			padData.hw_stickY[hw] = -ReadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY);
			padData.hw_substickX[hw] = ReadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTX);
			padData.hw_substickY[hw] = -ReadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTY);

		}

		if (i == 0) {
			const uint32_t hw = INPUT_HW_KEYBOARD;
			padData.hw_connected[hw] = true;
			padData.hw_buttons_h[hw] = keyboardNow;
			padData.hw_buttons_d[hw] = keyboardDown;
			padData.hw_buttons_r[hw] = keyboardUp;
		}

		// The mouse, on channel 0: its buttons as their own profile, and the pointer while it is being used
		if (i == 0)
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

		// Touch belongs to channel 0 and stays out of the hardware profiles
		if (i == 0 && touchPoint.phase != TouchPhase::None) {
			padData.touchCount = 1;
			padData.touch[0] = touchPoint;
		}

		controller[i]->update(padData, deltaTime);
		updateRumble(i);
	}
}
