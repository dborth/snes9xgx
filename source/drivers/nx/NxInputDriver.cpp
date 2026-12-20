/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxInputDriver.cpp
 ***************************************************************************/
#include "NxInputDriver.h"
#include "../Platform.h"
#include "../InputController.h"
#include <cmath>
#include <cstring>
#include <initializer_list>

// The touch screen reports in the handheld panel's 1280x720 pixels
static const float kTouchWidth = 1280.0f;
static const float kTouchHeight = 720.0f;

// libnx reports sticks as signed 16 bit
static const float kStickMax = 32767.0f;

// How far a single Joy-Con's stick is pushed before it counts as a direction button (the same as the
// deadzone the games read a stick with, see ANALOG_SENSITIVITY in pad.cpp)
static const float kStickDirThreshold = 30.0f / 128.0f;

static inline float clampf(float v, float lo, float hi) {
	return (v < lo) ? lo : (v > hi) ? hi : v;
}

// A Pro Controller, a pair of Joy-Cons and the console's own controls in handheld mode all have the same buttons
static uint32_t MapStandard(u64 buttons) {
	uint32_t mask = INPUT_BTN_NONE;
	if (buttons & HidNpadButton_A)      mask |= INPUT_BTN_A;
	if (buttons & HidNpadButton_B)      mask |= INPUT_BTN_B;
	if (buttons & HidNpadButton_X)      mask |= INPUT_BTN_X;
	if (buttons & HidNpadButton_Y)      mask |= INPUT_BTN_Y;
	if (buttons & HidNpadButton_Up)     mask |= INPUT_BTN_UP;
	if (buttons & HidNpadButton_Down)   mask |= INPUT_BTN_DOWN;
	if (buttons & HidNpadButton_Left)   mask |= INPUT_BTN_LEFT;
	if (buttons & HidNpadButton_Right)  mask |= INPUT_BTN_RIGHT;
	if (buttons & HidNpadButton_Plus)   mask |= INPUT_BTN_PLUS;
	if (buttons & HidNpadButton_Minus)  mask |= INPUT_BTN_MINUS;
	if (buttons & HidNpadButton_L)      mask |= INPUT_TRIGGER_L;
	if (buttons & HidNpadButton_R)      mask |= INPUT_TRIGGER_R;
	if (buttons & HidNpadButton_ZL)     mask |= INPUT_TRIGGER_ZL;
	if (buttons & HidNpadButton_ZR)     mask |= INPUT_TRIGGER_ZR;
	if (buttons & HidNpadButton_StickL) mask |= INPUT_THUMB_L;
	if (buttons & HidNpadButton_StickR) mask |= INPUT_THUMB_R;
	return mask;
}

// A single Joy-Con is held sideways, and its four buttons are named by where they are then: right is A,
// bottom B, top X and left Y; SL and SR are L and R, again by position; the stick is the left stick.
//
// The left Joy-Con is turned a quarter turn counterclockwise (stick on the left, the D-pad buttons on
// the right): its Down is then on the right, Left at the bottom, Right on top and Up on the left. SL is
// then on the left and SR on the right.
static uint32_t MapJoyConLeft(u64 buttons) {
	uint32_t mask = INPUT_BTN_NONE;
	if (buttons & HidNpadButton_Down)    mask |= INPUT_BTN_A;
	if (buttons & HidNpadButton_Left)    mask |= INPUT_BTN_B;
	if (buttons & HidNpadButton_Right)   mask |= INPUT_BTN_X;
	if (buttons & HidNpadButton_Up)      mask |= INPUT_BTN_Y;
	if (buttons & HidNpadButton_Minus)   mask |= INPUT_BTN_MINUS;
	if (buttons & HidNpadButton_LeftSL)  mask |= INPUT_TRIGGER_L;
	if (buttons & HidNpadButton_LeftSR)  mask |= INPUT_TRIGGER_R;
	if (buttons & HidNpadButton_StickL)  mask |= INPUT_THUMB_L;
	return mask;
}

// The right Joy-Con is turned a quarter turn clockwise (stick on the left again): its X is then on the
// right, A at the bottom, Y on top and B on the left. SL is
// on the left and SR on the right here too: the rail has them the other way round from the left one.
static uint32_t MapJoyConRight(u64 buttons) {
	uint32_t mask = INPUT_BTN_NONE;
	if (buttons & HidNpadButton_X)       mask |= INPUT_BTN_A;
	if (buttons & HidNpadButton_A)       mask |= INPUT_BTN_B;
	if (buttons & HidNpadButton_Y)       mask |= INPUT_BTN_X;
	if (buttons & HidNpadButton_B)       mask |= INPUT_BTN_Y;
	if (buttons & HidNpadButton_Plus)    mask |= INPUT_BTN_PLUS;
	if (buttons & HidNpadButton_RightSL) mask |= INPUT_TRIGGER_L;
	if (buttons & HidNpadButton_RightSR) mask |= INPUT_TRIGGER_R;
	if (buttons & HidNpadButton_StickR)  mask |= INPUT_THUMB_L;
	return mask;
}

// A stick as direction buttons; diagonals give two. The stick's up is positive
static uint32_t StickDirections(float x, float y) {
	uint32_t mask = INPUT_BTN_NONE;
	if (y > kStickDirThreshold)       mask |= INPUT_BTN_UP;
	else if (y < -kStickDirThreshold) mask |= INPUT_BTN_DOWN;
	if (x < -kStickDirThreshold)      mask |= INPUT_BTN_LEFT;
	else if (x > kStickDirThreshold)  mask |= INPUT_BTN_RIGHT;
	return mask;
}

// The hardware profile a pad is reported as, from what is connected to it
static uint32_t ProfileFor(const PadState& pad) {
	if (padIsHandheld(&pad))
		return INPUT_HW_SWITCH_JOYCONS;

	const u32 style = padGetStyleSet(&pad);
	if (style & HidNpadStyleTag_NpadJoyDual)
		return INPUT_HW_SWITCH_JOYCONS;
	if (style & HidNpadStyleTag_NpadJoyLeft)
		return INPUT_HW_SWITCH_JOYCON_L;
	if (style & HidNpadStyleTag_NpadJoyRight)
		return INPUT_HW_SWITCH_JOYCON_R;
	return INPUT_HW_SWITCH_PRO;
}

// Which Joy-Con of a pair are really there. A pair in dual mode, or attached to the console in handheld mode,
// can be a Joy-Con short (it ran flat, went out of range or was never attached), and its slot in the power
// info then holds nothing useful, so only the sides the system says are connected count. If the system flags
// neither side, both are taken to be there
static void ConnectedSides(const HidNpadCommonState& state, bool sides[2]) {
	sides[0] = (state.attributes & HidNpadAttribute_IsLeftConnected) != 0;
	sides[1] = (state.attributes & HidNpadAttribute_IsRightConnected) != 0;
	if (!sides[0] && !sides[1])
		sides[0] = sides[1] = true;
}

// A controller's battery as 0-100 (libnx reports 0-4) and whether it is charging. It is always the battery of the
// controller itself, never the console's:
//  - a Pro Controller or a single Joy-Con: its own battery
//  - a detached pair of Joy-Con (dual mode): the lower of the two, and charging only when both are
//  - Joy-Con attached to the console (handheld mode): the same, of the Joy-Con that are attached
// A pair with only one Joy-Con present reports that Joy-Con's battery
static void ReadBattery(const PadState& pad, int channel, uint32_t hw, uint32_t& level, bool& charging) {
	HidPowerInfo info[2] = {};
	bool use[2] = { true, false };
	HidNpadCommonState state = {};

	if (padIsHandheld(&pad)) {
		hidGetNpadStatesHandheld(HidNpadIdType_Handheld, &state, 1);
		hidGetNpadPowerInfoSplit(HidNpadIdType_Handheld, &info[0], &info[1]);
		ConnectedSides(state, use);
	} else {
		const HidNpadIdType id = (HidNpadIdType)(HidNpadIdType_No1 + channel);
		if (hw == INPUT_HW_SWITCH_JOYCONS) {
			hidGetNpadStatesJoyDual(id, &state, 1);
			hidGetNpadPowerInfoSplit(id, &info[0], &info[1]);
			ConnectedSides(state, use);
		} else {
			hidGetNpadPowerInfoSingle(id, &info[0]);
		}
	}

	u32 battery = 4;
	bool allCharging = true;
	for (int s = 0; s < 2; s++) {
		if (!use[s]) continue;
		if (info[s].battery_level < battery) battery = info[s].battery_level;
		if (!info[s].is_charging) allCharging = false;
	}
	charging = allCharging;
	level = battery * 25;
}

NxInputDriver::NxInputDriver()
	: lastTouchCount(0), touchReady(false)
{
	memset(pads, 0, sizeof(pads));
	memset(vibHandles, 0, sizeof(vibHandles));
	for (int i = 0; i < kChannels; i++) {
		vibHandleCount[i] = 0;
		vibStyle[i] = 0;
		stickDirs[i] = INPUT_BTN_NONE;
		vibHandheld[i] = false;
		vibLastOn[i] = false;
		rumbleRequest[i] = false;
		menuRumbleFrames[i] = 0;
		menuRumbleGapFrames[i] = 0;
		tapPending[i] = false;
		tapFrames[i] = 0;
		tapGapFrames[i] = 0;
	}
}

NxInputDriver::~NxInputDriver() {}

void NxInputDriver::init() {
	padConfigureInput(kChannels, HidNpadStyleSet_NpadStandard);

	// Player 1 also takes the console's own controls in handheld mode
	padInitialize(&pads[0], HidNpadIdType_No1, HidNpadIdType_Handheld);
	padInitialize(&pads[1], HidNpadIdType_No2);
	padInitialize(&pads[2], HidNpadIdType_No3);
	padInitialize(&pads[3], HidNpadIdType_No4);

	hidInitializeTouchScreen();
	touchReady = true;

	InitUserInputControllers();
}

void NxInputDriver::shutdown() {
	stopAllRumble();
}

// The vibration handles depend on which kind of controller is in use, so they are made
// again whenever that changes (a controller swapped, handheld mode entered)
void NxInputDriver::refreshVibrationDevices(int channel) {
	const PadState& pad = pads[channel];
	const bool handheld = padIsHandheld(&pad);
	const u32 style = padGetStyleSet(&pad);

	if (vibStyle[channel] == style && vibHandheld[channel] == handheld && vibStyle[channel] != 0)
		return;

	vibStyle[channel] = style;
	vibHandheld[channel] = handheld;
	vibHandleCount[channel] = 0;

	HidNpadIdType id = (HidNpadIdType)(HidNpadIdType_No1 + channel);
	HidNpadStyleTag tag;
	int count = 2;

	if (handheld) {
		id = HidNpadIdType_Handheld;
		tag = HidNpadStyleTag_NpadHandheld;
	} else if (style & HidNpadStyleTag_NpadFullKey) {
		tag = HidNpadStyleTag_NpadFullKey;
	} else if (style & HidNpadStyleTag_NpadJoyDual) {
		tag = HidNpadStyleTag_NpadJoyDual;
	} else if (style & HidNpadStyleTag_NpadJoyLeft) {
		tag = HidNpadStyleTag_NpadJoyLeft;
		count = 1;
	} else if (style & HidNpadStyleTag_NpadJoyRight) {
		tag = HidNpadStyleTag_NpadJoyRight;
		count = 1;
	} else {
		return; // nothing connected, or a style without vibration
	}

	if (R_SUCCEEDED(hidInitializeVibrationDevices(vibHandles[channel], count, id, tag)))
		vibHandleCount[channel] = count;
}

void NxInputDriver::sendVibration(int channel, bool on, float amplitude) {
	if (vibHandleCount[channel] == 0 || (!on && !vibLastOn[channel]))
		return;

	HidVibrationValue value;
	value.amp_low = on ? amplitude : 0.0f;
	value.freq_low = 160.0f;
	value.amp_high = on ? amplitude : 0.0f;
	value.freq_high = 320.0f;

	HidVibrationValue values[kMaxHandles] = { value, value };
	hidSendVibrationValues(vibHandles[channel], values, vibHandleCount[channel]);
	vibLastOn[channel] = on;
}

void NxInputDriver::setRumble(int channel, bool rumble) {
	if (channel >= 0 && channel < kChannels && rumble)
		rumbleRequest[channel] = true;
}

void NxInputDriver::pulse(int channel, Haptic kind, uint32_t) {
	// Touch only ever happens on the console itself, which is channel 0's controller, so the source needs no routing here
	if (kind == Haptic::Tap) {
		if (channel >= 0 && channel < kChannels)
			tapPending[channel] = true;
	} else {
		setRumble(channel, true);
	}
}

void NxInputDriver::stopAllRumble() {
	for (int i = 0; i < kChannels; i++) {
		rumbleRequest[i] = false;
		menuRumbleFrames[i] = 0;
		menuRumbleGapFrames[i] = 0;
		tapPending[i] = false;
		tapFrames[i] = 0;
		tapGapFrames[i] = 0;
		vibLastOn[i] = true; // forces the stop to be sent even if we think it is already off
		sendVibration(i, false, 0.0f);
	}
}

void NxInputDriver::update() {
	const float screenWidth = (float)platform->getVideo()->getScreenWidth();
	const float screenHeight = (float)platform->getVideo()->getScreenHeight();
	const float deltaTime = platform->getVideo()->getDeltaTime();

	// Touch is read once and belongs to channel 0. Every contact goes to the tracker, which follows the first finger
	TouchPoint touchPoint;
	if (touchReady) {
		HidTouchScreenState touch = {};
		if (hidGetTouchScreenStates(&touch, 1) > 0) {
			lastTouchCount = 0;
			for (s32 k = 0; k < touch.count && lastTouchCount < kMaxTouches; k++) {
				TouchSample& s = lastTouches[lastTouchCount++];
				s.id = (int32_t)touch.touches[k].finger_id;
				TouchMapToCanvas((float)touch.touches[k].x, (float)touch.touches[k].y, kTouchWidth, kTouchHeight,
					screenWidth, screenHeight, s.x, s.y);
			}
		}
		// (a frame that brings no state at all repeats the last one, rather than lifting the finger)
		touchPoint = touchTracker.update(lastTouches, lastTouchCount);
	}

	for (int i = 0; i < kChannels; i++) {
		PadState& pad = pads[i];
		padUpdate(&pad);

		InputPadData padData;

		if (padIsConnected(&pad)) {
			const uint32_t hw = ProfileFor(pad);
			uint32_t (*map)(u64) = MapStandard;
			if (hw == INPUT_HW_SWITCH_JOYCON_L) map = MapJoyConLeft;
			else if (hw == INPUT_HW_SWITCH_JOYCON_R) map = MapJoyConRight;

			padData.hw_connected[hw] = true;
			ReadBattery(pad, i, hw, padData.hw_battery_level[hw], padData.hw_charging[hw]);
			padData.battery_level = padData.hw_battery_level[hw];
			padData.hw_buttons_d[hw] = map(padGetButtonsDown(&pad));
			padData.hw_buttons_h[hw] = map(padGetButtons(&pad));
			padData.hw_buttons_r[hw] = map(padGetButtonsUp(&pad));

			const HidAnalogStickState left = padGetStickPos(&pad, 0);
			const HidAnalogStickState right = padGetStickPos(&pad, 1);
			const float lx = clampf(left.x / kStickMax, -1.0f, 1.0f), ly = clampf(left.y / kStickMax, -1.0f, 1.0f);
			const float rx = clampf(right.x / kStickMax, -1.0f, 1.0f), ry = clampf(right.y / kStickMax, -1.0f, 1.0f);

			if (hw == INPUT_HW_SWITCH_JOYCON_L || hw == INPUT_HW_SWITCH_JOYCON_R) {
				// The one stick, as the left stick, turned with the controller: a quarter turn
				// counterclockwise (left Joy-Con) or clockwise (right Joy-Con)
				const bool isLeft = (hw == INPUT_HW_SWITCH_JOYCON_L);
				const float sx = isLeft ? lx : rx, sy = isLeft ? ly : ry;
				padData.hw_stickX[hw] = isLeft ? -sy : sy;
				padData.hw_stickY[hw] = isLeft ? sx : -sx;
			} else {
				padData.hw_stickX[hw] = lx;
				padData.hw_stickY[hw] = ly;
				padData.hw_substickX[hw] = rx;
				padData.hw_substickY[hw] = ry;
			}
		}

		controller[i]->setSideways(false);

		// USB mouse, on channel 0: its own hardware profile for the buttons, and the pointer while it is
		// being used. A touch takes the pointer over for as long as the screen is touched (see InputController).
		if (i == 0)
			mousePointer.apply(platform->getMouse(), deltaTime, (int)screenWidth, (int)screenHeight, padData);

		// Merge the aggregate state
		for (uint32_t hw = 0; hw < INPUT_HW_MAX; hw++) {
			if (!padData.hw_connected[hw]) continue;
			padData.buttons_d |= padData.hw_buttons_d[hw];
			padData.buttons_h |= padData.hw_buttons_h[hw];
			padData.buttons_r |= padData.hw_buttons_r[hw];
			if (std::abs(padData.hw_stickX[hw]) > std::abs(padData.stickX))          padData.stickX = padData.hw_stickX[hw];
			if (std::abs(padData.hw_stickY[hw]) > std::abs(padData.stickY))          padData.stickY = padData.hw_stickY[hw];
			if (std::abs(padData.hw_substickX[hw]) > std::abs(padData.substickX))    padData.substickX = padData.hw_substickX[hw];
			if (std::abs(padData.hw_substickY[hw]) > std::abs(padData.substickY))    padData.substickY = padData.hw_substickY[hw];
		}

		// A single Joy-Con's D-pad is its stick (its four buttons are the face buttons when it is held
		// sideways), so the stick is also reported as direction buttons, for games to map. They go in the
		// Joy-Con's own profile only, after the merge: the menu already reads the stick itself, and would
		// otherwise step through the elements while the stick is moving the pointer
		uint32_t dirs = INPUT_BTN_NONE;
		for (uint32_t hw : { INPUT_HW_SWITCH_JOYCON_L, INPUT_HW_SWITCH_JOYCON_R }) {
			if (!padData.hw_connected[hw]) continue;
			dirs = StickDirections(padData.hw_stickX[hw], padData.hw_stickY[hw]);
			padData.hw_buttons_h[hw] |= dirs;
			padData.hw_buttons_d[hw] |= dirs & ~stickDirs[i];
			padData.hw_buttons_r[hw] |= stickDirs[i] & ~dirs;
		}
		stickDirs[i] = dirs;

		// Touch belongs to channel 0 and stays out of the hardware profiles: the InputController turns it into taps and
		// drags, and the pointer and the A button follow from that. A game cannot map it.
		if (i == 0 && touchPoint.phase != TouchPhase::None) {
			padData.touchCount = 1;
			padData.touch[0] = touchPoint;
		}

		controller[i]->update(padData, deltaTime);


		// Menu (hover) rumble: a short tick with an enforced silent gap afterward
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

		// A recognized touch tap: the lightest pulse, one frame, with its own short gap. It goes out next to the menu tick,
		// which wins if both are due.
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

		// A light tap for menu ticks
		const bool motorOn = (menuWantRumble || tapWant) && isRumbleEnabled();

		refreshVibrationDevices(i);
		sendVibration(i, motorOn, menuWantRumble ? 0.4f : kTapAmplitude);
	}
}
