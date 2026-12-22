/****************************************************************************
 * Platform Abstraction Layer (WUT driver)
 * Daryl Borth 2026
 * WutInputDriver.cpp
 ***************************************************************************/
#include "WutInputDriver.h"
#include "WutVideoDriver.h"
#include "../Platform.h"
#include "../InputController.h"
#include "../InputData.h"

#include <vpad/input.h>
#include <padscore/kpad.h>
#include <padscore/wpad.h>
#include <sysapp/switch.h>
#include <cmath>
#include <algorithm>

// Menu-hover rumble pattern for the Wii U GamePad. VPAD supports variable amplitude
static uint8_t vpadRumblePattern[6] = {
	0x60, 0x60, 0x60, 0x60, 0x60, 0x60
};

// A touch tap on the GamePad: fewer motor-on bits, and for less time, than the menu tick above. Needs tuning on hardware.
static uint8_t vpadTapPattern[1] = {
	0x20
};

static inline float clampf(float v, float lo, float hi) {
	return (v < lo) ? lo : (v > hi) ? hi : v;
}

// Copies the persistent per-profile state (held buttons + analog stick/
// orientation) for hardware index `hw` from src into dst. Deliberately
// excludes hw_buttons_d/hw_buttons_r - those are one-frame events
static void CarryForwardHwProfile(InputPadData& dst, const InputPadData& src, uint32_t hw) {
	dst.hw_connected[hw] = src.hw_connected[hw];
	dst.hw_battery_level[hw] = src.hw_battery_level[hw];
	dst.hw_charging[hw]  = src.hw_charging[hw];
	dst.hw_buttons_h[hw] = src.hw_buttons_h[hw];
	dst.hw_stickX[hw]    = src.hw_stickX[hw];
	dst.hw_stickY[hw]    = src.hw_stickY[hw];
	dst.hw_substickX[hw] = src.hw_substickX[hw];
	dst.hw_substickY[hw] = src.hw_substickY[hw];
	dst.hw_gforceX[hw]   = src.hw_gforceX[hw];
	dst.hw_gforceY[hw]   = src.hw_gforceY[hw];
	dst.hw_gforceZ[hw]   = src.hw_gforceZ[hw];
	dst.hw_pitch[hw]     = src.hw_pitch[hw];
	dst.hw_roll[hw]      = src.hw_roll[hw];
	dst.hw_yaw[hw]       = src.hw_yaw[hw];
}

/****************************************************************************
 * Hardware Mapping Helpers
 ***************************************************************************/
static uint32_t MapVPADToGeneric(uint32_t vpad_btns) {
	uint32_t mask = INPUT_BTN_NONE;
	if (vpad_btns & VPAD_BUTTON_A)       mask |= INPUT_BTN_A;
	if (vpad_btns & VPAD_BUTTON_B)       mask |= INPUT_BTN_B;
	if (vpad_btns & VPAD_BUTTON_X)       mask |= INPUT_BTN_X;
	if (vpad_btns & VPAD_BUTTON_Y)       mask |= INPUT_BTN_Y;
	if (vpad_btns & VPAD_BUTTON_UP)      mask |= INPUT_BTN_UP;
	if (vpad_btns & VPAD_BUTTON_DOWN)    mask |= INPUT_BTN_DOWN;
	if (vpad_btns & VPAD_BUTTON_LEFT)    mask |= INPUT_BTN_LEFT;
	if (vpad_btns & VPAD_BUTTON_RIGHT)   mask |= INPUT_BTN_RIGHT;
	if (vpad_btns & VPAD_BUTTON_PLUS)    mask |= INPUT_BTN_PLUS;
	if (vpad_btns & VPAD_BUTTON_MINUS)   mask |= INPUT_BTN_MINUS;
	if (vpad_btns & VPAD_BUTTON_HOME)    mask |= INPUT_BTN_HOME;
	if (vpad_btns & VPAD_BUTTON_L)       mask |= INPUT_TRIGGER_L;
	if (vpad_btns & VPAD_BUTTON_R)       mask |= INPUT_TRIGGER_R;
	if (vpad_btns & VPAD_BUTTON_ZL)      mask |= INPUT_TRIGGER_ZL;
	if (vpad_btns & VPAD_BUTTON_ZR)      mask |= INPUT_TRIGGER_ZR;
	if (vpad_btns & VPAD_BUTTON_STICK_L) mask |= INPUT_THUMB_L;
	if (vpad_btns & VPAD_BUTTON_STICK_R) mask |= INPUT_THUMB_R;
	return mask;
}

static uint32_t MapKPADCoreToGeneric(uint32_t kpad_btns) {
	uint32_t mask = INPUT_BTN_NONE;
	if (kpad_btns & WPAD_BUTTON_A)     mask |= INPUT_BTN_A;
	if (kpad_btns & WPAD_BUTTON_B)     mask |= INPUT_BTN_B;
	if (kpad_btns & WPAD_BUTTON_1)     mask |= INPUT_BTN_1;
	if (kpad_btns & WPAD_BUTTON_2)     mask |= INPUT_BTN_2;
	if (kpad_btns & WPAD_BUTTON_UP)    mask |= INPUT_BTN_UP;
	if (kpad_btns & WPAD_BUTTON_DOWN)  mask |= INPUT_BTN_DOWN;
	if (kpad_btns & WPAD_BUTTON_LEFT)  mask |= INPUT_BTN_LEFT;
	if (kpad_btns & WPAD_BUTTON_RIGHT) mask |= INPUT_BTN_RIGHT;
	if (kpad_btns & WPAD_BUTTON_PLUS)  mask |= INPUT_BTN_PLUS;
	if (kpad_btns & WPAD_BUTTON_MINUS) mask |= INPUT_BTN_MINUS;
	if (kpad_btns & WPAD_BUTTON_HOME)  mask |= INPUT_BTN_HOME;
	return mask;
}

static uint32_t MapKPADProToGeneric(uint32_t pro_btns) {
	uint32_t mask = INPUT_BTN_NONE;
	if (pro_btns & WPAD_PRO_BUTTON_A)       mask |= INPUT_BTN_A;
	if (pro_btns & WPAD_PRO_BUTTON_B)       mask |= INPUT_BTN_B;
	if (pro_btns & WPAD_PRO_BUTTON_X)       mask |= INPUT_BTN_X;
	if (pro_btns & WPAD_PRO_BUTTON_Y)       mask |= INPUT_BTN_Y;
	if (pro_btns & WPAD_PRO_BUTTON_UP)      mask |= INPUT_BTN_UP;
	if (pro_btns & WPAD_PRO_BUTTON_DOWN)    mask |= INPUT_BTN_DOWN;
	if (pro_btns & WPAD_PRO_BUTTON_LEFT)    mask |= INPUT_BTN_LEFT;
	if (pro_btns & WPAD_PRO_BUTTON_RIGHT)   mask |= INPUT_BTN_RIGHT;
	if (pro_btns & WPAD_PRO_BUTTON_PLUS)    mask |= INPUT_BTN_PLUS;
	if (pro_btns & WPAD_PRO_BUTTON_MINUS)   mask |= INPUT_BTN_MINUS;
	if (pro_btns & WPAD_PRO_BUTTON_HOME)    mask |= INPUT_BTN_HOME;
	if (pro_btns & WPAD_PRO_TRIGGER_L)      mask |= INPUT_TRIGGER_L;
	if (pro_btns & WPAD_PRO_TRIGGER_R)      mask |= INPUT_TRIGGER_R;
	if (pro_btns & WPAD_PRO_TRIGGER_ZL)     mask |= INPUT_TRIGGER_ZL;
	if (pro_btns & WPAD_PRO_TRIGGER_ZR)     mask |= INPUT_TRIGGER_ZR;
	if (pro_btns & WPAD_PRO_BUTTON_STICK_L) mask |= INPUT_THUMB_L;
	if (pro_btns & WPAD_PRO_BUTTON_STICK_R) mask |= INPUT_THUMB_R;
	return mask;
}

static uint32_t MapKPADClassicToGeneric(uint32_t cls_btns) {
	uint32_t mask = INPUT_BTN_NONE;
	if (cls_btns & WPAD_CLASSIC_BUTTON_A)      mask |= INPUT_BTN_A;
	if (cls_btns & WPAD_CLASSIC_BUTTON_B)      mask |= INPUT_BTN_B;
	if (cls_btns & WPAD_CLASSIC_BUTTON_X)      mask |= INPUT_BTN_X;
	if (cls_btns & WPAD_CLASSIC_BUTTON_Y)      mask |= INPUT_BTN_Y;
	if (cls_btns & WPAD_CLASSIC_BUTTON_UP)     mask |= INPUT_BTN_UP;
	if (cls_btns & WPAD_CLASSIC_BUTTON_DOWN)   mask |= INPUT_BTN_DOWN;
	if (cls_btns & WPAD_CLASSIC_BUTTON_LEFT)   mask |= INPUT_BTN_LEFT;
	if (cls_btns & WPAD_CLASSIC_BUTTON_RIGHT)  mask |= INPUT_BTN_RIGHT;
	if (cls_btns & WPAD_CLASSIC_BUTTON_PLUS)   mask |= INPUT_BTN_PLUS;
	if (cls_btns & WPAD_CLASSIC_BUTTON_MINUS)  mask |= INPUT_BTN_MINUS;
	if (cls_btns & WPAD_CLASSIC_BUTTON_HOME)   mask |= INPUT_BTN_HOME;
	if (cls_btns & WPAD_CLASSIC_BUTTON_L)      mask |= INPUT_TRIGGER_L;
	if (cls_btns & WPAD_CLASSIC_BUTTON_R)      mask |= INPUT_TRIGGER_R;
	if (cls_btns & WPAD_CLASSIC_BUTTON_ZL)     mask |= INPUT_TRIGGER_ZL;
	if (cls_btns & WPAD_CLASSIC_BUTTON_ZR)     mask |= INPUT_TRIGGER_ZR;
	return mask;
}

static uint32_t MapKPADNunchukToGeneric(uint32_t wpad_btns) {
	uint32_t mask = INPUT_BTN_NONE;

	if (wpad_btns & WPAD_NUNCHUK_BUTTON_Z) mask |= INPUT_TRIGGER_ZL;
	if (wpad_btns & WPAD_NUNCHUK_BUTTON_C) mask |= INPUT_TRIGGER_L;

	return mask;
}

// One Euro Filter tuning for the Wiimote IR pointer (see OneEuroFilter.h).
// KPAD delivers samples much faster than our ~60Hz update rate, so without
// smoothing the raw per-sample noise (and the coarser stride of only
// consuming one sample per frame) reads as a jerky cursor compared to
// libogc's WPAD IR handling on Wii, which is already smoothed internally.
//
// minCutoff: smoothing strength when the pointer is essentially still.
// Lower = less jitter at rest but more lag when motion starts. Chosen to
// noticeably calm hand-tremor-level jitter without feeling "stuck".
// beta: how quickly smoothing backs off as speed increases, in units of
// screen-pixels/sec of underlying signal speed. Tuned so a deliberate,
// fast pointer swipe across the screen tracks with negligible lag while a
// small idle wobble is still heavily damped.
static constexpr float IR_MIN_CUTOFF = 0.8f;
static constexpr float IR_BETA = 0.015f;

WutInputDriver::WutInputDriver() : drcLastRawBattery(0xFF) {
	for (int i = 0; i < 4; i++) {
		rumbleRequest[i] = false;
		menuRumbleFrames[i] = 0;
		menuRumbleGapFrames[i] = 0;
		tapPending[i] = false;
		tapTargetHw[i] = INPUT_HW_MAX;
		tapActiveHw[i] = INPUT_HW_MAX;
		tapFrames[i] = 0;
		tapGapFrames[i] = 0;
		irFilterX[i].setParams(IR_MIN_CUTOFF, IR_BETA);
		irFilterY[i].setParams(IR_MIN_CUTOFF, IR_BETA);
		irSmoothInit[i] = false;
	}
}

// KPADReadEx can return multiple buffered samples per call (newest to oldest).
// We only need a small buffer - just enough to detect/skip a KPAD_ERROR_NO_SAMPLES
// frame without discarding real motion.
static constexpr uint32_t KPAD_SAMPLE_BUFFER = 4;

WutInputDriver::~WutInputDriver() {
	shutdown();
}

void WutInputDriver::init() {
	KPADInit();
	WPADEnableURCC(TRUE);
	WPADEnableWiiRemote(TRUE);
	OSEnableHomeButtonMenu(FALSE);
	InitUserInputControllers();
}

void WutInputDriver::stopAllRumble() {
	for (int i = 0; i < 4; i++) {
		WPADControlMotor((WPADChan)i, FALSE);
		rumbleRequest[i] = false;
		menuRumbleFrames[i] = 0;
		menuRumbleGapFrames[i] = 0;
		tapPending[i] = false;
		tapFrames[i] = 0;
		tapGapFrames[i] = 0;
	}
	VPADStopMotor(VPAD_CHAN_0);
}

void WutInputDriver::shutdown() {
	stopAllRumble();

	// Restore the system default before handing control back to the OS/loader.
	OSEnableHomeButtonMenu(TRUE);
}

void WutInputDriver::openHomeButtonOverlay() {
	_SYSSwitchToHBMWithMode(0);
}

void WutInputDriver::setRumble(int channel, bool rumble) {
	if (channel >= 0 && channel < 4) {
		rumbleRequest[channel] = rumble;
	}
}

void WutInputDriver::pulse(int channel, Haptic kind, uint32_t sourceHw) {
	if (kind == Haptic::Tap) {
		// Only the device that was touched: a GamePad tap must not buzz the Wiimote
		if (channel >= 0 && channel < 4) {
			tapPending[channel] = true;
			tapTargetHw[channel] = sourceHw;
		}
	} else {
		setRumble(channel, true);
	}
}

void WutInputDriver::update() {
	float screenWidth = (float)platform->getVideo()->getScreenWidth();
	float screenHeight = (float)platform->getVideo()->getScreenHeight();

	for (int i = 3; i >= 0; i--) {
		InputPadData padData;

		// VPAD Processing (GamePad, Channel 0 Only)
		if (i == 0) {
			VPADStatus vpadStatus;
			VPADReadError vpadError;
			VPADRead(VPAD_CHAN_0, &vpadStatus, 1, &vpadError);

			if (vpadError == VPAD_READ_SUCCESS) {
				padData.hw_connected[INPUT_HW_DRC] = true;
				padData.battery_level = vpadStatus.battery * 25; // normalize to 0-100
				DrcBatteryFromRaw(vpadStatus.battery, padData.hw_battery_level[INPUT_HW_DRC], padData.hw_charging[INPUT_HW_DRC]);
				if (vpadStatus.battery != drcLastRawBattery) {
					drcLastRawBattery = vpadStatus.battery;
				}

				padData.hw_buttons_d[INPUT_HW_DRC] = MapVPADToGeneric(vpadStatus.trigger);
				padData.hw_buttons_h[INPUT_HW_DRC] = MapVPADToGeneric(vpadStatus.hold);
				padData.hw_buttons_r[INPUT_HW_DRC] = MapVPADToGeneric(vpadStatus.release);

				padData.hw_stickX[INPUT_HW_DRC] = clampf(vpadStatus.leftStick.x, -1.0f, 1.0f);
				padData.hw_stickY[INPUT_HW_DRC] = clampf(vpadStatus.leftStick.y, -1.0f, 1.0f);
				padData.hw_substickX[INPUT_HW_DRC] = clampf(vpadStatus.rightStick.x, -1.0f, 1.0f);
				padData.hw_substickY[INPUT_HW_DRC] = clampf(vpadStatus.rightStick.y, -1.0f, 1.0f);

				padData.hw_gforceX[INPUT_HW_DRC] = vpadStatus.accelerometer.acc.x;
				padData.hw_gforceY[INPUT_HW_DRC] = vpadStatus.accelerometer.acc.y;
				padData.hw_gforceZ[INPUT_HW_DRC] = vpadStatus.accelerometer.acc.z;
				padData.hw_pitch[INPUT_HW_DRC] = vpadStatus.angle.x * 360.0f;
				padData.hw_roll[INPUT_HW_DRC]  = vpadStatus.angle.y * 360.0f;
				padData.hw_yaw[INPUT_HW_DRC]   = vpadStatus.angle.z * 360.0f;

				// Touch screen: one contact at most. The InputController turns it into taps and drags
				TouchSample drcSample = { 0, 0.0f, 0.0f };
				int drcSamples = 0;

				if (vpadStatus.tpNormal.touched != 0) {
					VPADTouchData calib;
					VPADGetTPCalibratedPoint(VPAD_CHAN_0, &calib, &vpadStatus.tpNormal);

					// DRC native touch space is 1280x720
					TouchMapToCanvas((float)calib.x, (float)calib.y, 1280.0f, 720.0f,
						static_cast<WutVideoDriver *>(platform->getVideo())->getTargetView(OutputTarget::DRC), drcSample.x, drcSample.y);
					drcSamples = 1;
				}

				const TouchPoint drcTouch = drcTouchTracker.update(&drcSample, drcSamples);
				if (drcTouch.phase != TouchPhase::None) {
					padData.touchCount = 1;
					padData.touch[0] = drcTouch;
					padData.touchHw = INPUT_HW_DRC;
				}

				// Remember this frame's held/analog state so a later tick
				// with no new packet (still connected) can carry it forward
				CarryForwardHwProfile(drcCache, padData, INPUT_HW_DRC);
				drcCache.battery_level = padData.battery_level;
				drcCache.touchCount    = padData.touchCount;
				drcCache.touch[0]      = padData.touch[0];
				drcCache.touchHw       = padData.touchHw;
			} else if (vpadError == VPAD_READ_NO_SAMPLES || vpadError == VPAD_READ_BUSY) {
				// No new packet arrived this tick, but the GamePad hasn't
				// been reported disconnected either
				if (drcCache.hw_connected[INPUT_HW_DRC]) {
					CarryForwardHwProfile(padData, drcCache, INPUT_HW_DRC);
					padData.battery_level = drcCache.battery_level;
					// A finger that is down stays where it was; a touch that already ended or began is not repeated
					if (drcCache.touchCount > 0 && (drcCache.touch[0].phase == TouchPhase::Began ||
						drcCache.touch[0].phase == TouchPhase::Moved || drcCache.touch[0].phase == TouchPhase::Stationary)) {
						padData.touchCount = 1;
						padData.touch[0] = drcCache.touch[0];
						padData.touch[0].phase = TouchPhase::Stationary;
						padData.touchHw = INPUT_HW_DRC;
					}
				}
			} else {
				// A real error - treat as genuinely disconnected and stop carrying stale state forward
				drcCache = InputPadData();
				drcTouchTracker.reset();
			}
		}

		// KPAD Processing (Wiimotes, Extensions & Pro Controllers)
		KPADStatus kpadStatusBuf[KPAD_SAMPLE_BUFFER];
		KPADError kpadError = KPAD_ERROR_UNINITIALIZED;
		uint32_t kpadRead = KPADReadEx((KPADChan)i, kpadStatusBuf, KPAD_SAMPLE_BUFFER, &kpadError);

		// KPADReadEx can return count > 0 on a frame with no new report (stale/
		// cached data) - the error code, not the count, is what tells us the
		// sample is actually fresh. Consuming it unconditionally is what was
		// producing the periodic "skips a beat" stutter. Samples are ordered
		// newest-to-oldest, so index 0 is the one we want.
		if (kpadRead > 0 && kpadError == KPAD_ERROR_OK) {
			KPADStatus& kpadStatus = kpadStatusBuf[0];

			padData.hw_connected[INPUT_HW_WIIMOTE] = true;
			padData.battery_level = WPADGetBatteryLevel((WPADChan)i) * 25; // normalize to 0-100 range
			kpadCache[i].battery_level = padData.battery_level;
			padData.hw_battery_level[INPUT_HW_WIIMOTE] = padData.battery_level;
			// Default assumption for this fresh frame: no valid IR pointer
			kpadCache[i].validPointer = false;
			
			padData.hw_gforceX[INPUT_HW_WIIMOTE] = kpadStatus.acc.x;
			padData.hw_gforceY[INPUT_HW_WIIMOTE] = kpadStatus.acc.y;
			padData.hw_gforceZ[INPUT_HW_WIIMOTE] = kpadStatus.acc.z;

			if (kpadStatus.extensionType == WPAD_EXT_PRO_CONTROLLER) {
				padData.hw_connected[INPUT_HW_WUPC] = true;
				padData.hw_buttons_d[INPUT_HW_WUPC] = MapKPADProToGeneric(kpadStatus.pro.trigger);
				padData.hw_buttons_h[INPUT_HW_WUPC] = MapKPADProToGeneric(kpadStatus.pro.hold);
				padData.hw_buttons_r[INPUT_HW_WUPC] = MapKPADProToGeneric(kpadStatus.pro.release);

				padData.hw_stickX[INPUT_HW_WUPC] = clampf(kpadStatus.pro.leftStick.x, -1.0f, 1.0f);
				padData.hw_stickY[INPUT_HW_WUPC] = clampf(kpadStatus.pro.leftStick.y, -1.0f, 1.0f);
				padData.hw_substickX[INPUT_HW_WUPC] = clampf(kpadStatus.pro.rightStick.x, -1.0f, 1.0f);
				padData.hw_substickY[INPUT_HW_WUPC] = clampf(kpadStatus.pro.rightStick.y, -1.0f, 1.0f);

				controller[i]->setSideways(false);
			}
			else {
				// The Wiimote itself: its buttons and IR pointer, whatever is plugged into it
				padData.hw_buttons_d[INPUT_HW_WIIMOTE] = MapKPADCoreToGeneric(kpadStatus.trigger);
				padData.hw_buttons_h[INPUT_HW_WIIMOTE] = MapKPADCoreToGeneric(kpadStatus.hold);
				padData.hw_buttons_r[INPUT_HW_WIIMOTE] = MapKPADCoreToGeneric(kpadStatus.release);

				// Map IR pointer if active (a touch on the GamePad takes the pointer over in the InputController)
				if (kpadStatus.posValid && !padData.validPointer) {
					float rawX = clampf((kpadStatus.pos.x * 0.5f + 0.5f) * screenWidth, 0.0f, screenWidth);
					float rawY = clampf((kpadStatus.pos.y * 0.5f + 0.5f) * screenHeight, 0.0f, screenHeight);

					float deltaTime = platform->getVideo()->getDeltaTime();
					float smoothX, smoothY;

					if (!irSmoothInit[i]) {
						// First valid sample after acquiring (or re-acquiring) the sensor
						// bar - snap straight to it instead of smoothing from a stale/zero
						// position, which would otherwise show up as a visible snap-drag.
						irFilterX[i].reset();
						irFilterY[i].reset();
						smoothX = irFilterX[i].filter(rawX, deltaTime);
						smoothY = irFilterY[i].filter(rawY, deltaTime);
						irSmoothInit[i] = true;
					} else {
						smoothX = irFilterX[i].filter(rawX, deltaTime);
						smoothY = irFilterY[i].filter(rawY, deltaTime);
					}

					float cursorAngleDeg = std::atan2(kpadStatus.angle.y, kpadStatus.angle.x) * (180.0f / (float)M_PI);

					padData.validPointer = true;
					padData.isTouch = false;
					padData.cursor_x = smoothX;
					padData.cursor_y = smoothY;
					padData.cursor_angle = cursorAngleDeg;

					// Remember this frame's IR cursor so a later tick with no new packet won't cause it to drop out
					kpadCache[i].validPointer = true;
					kpadCache[i].isTouch = false;
					kpadCache[i].cursor_x = smoothX;
					kpadCache[i].cursor_y = smoothY;
					kpadCache[i].cursor_angle = cursorAngleDeg;
				} else if (!kpadStatus.posValid) {
					// Sensor bar tracking lost - reset the filter so we don't drag the
					// cursor toward a stale point when it's reacquired.
					irSmoothInit[i] = false;
				}

				// With anything plugged in it is held vertically, never sideways
				const bool extensionPlugged = (kpadStatus.extensionType != WPAD_EXT_CORE);
				controller[i]->setSideways(!extensionPlugged && getWiimoteOrientation() == WIIMOTE_ORIENTATION_HORIZONTAL);

				if (kpadStatus.extensionType == WPAD_EXT_CLASSIC || kpadStatus.extensionType == WPAD_EXT_MPLUS_CLASSIC) {
					padData.hw_connected[INPUT_HW_CLASSIC] = true;
					padData.hw_buttons_d[INPUT_HW_CLASSIC] = MapKPADClassicToGeneric(kpadStatus.classic.trigger);
					padData.hw_buttons_h[INPUT_HW_CLASSIC] = MapKPADClassicToGeneric(kpadStatus.classic.hold);
					padData.hw_buttons_r[INPUT_HW_CLASSIC] = MapKPADClassicToGeneric(kpadStatus.classic.release);

					padData.hw_stickX[INPUT_HW_CLASSIC] = clampf(kpadStatus.classic.leftStick.x, -1.0f, 1.0f);
					padData.hw_stickY[INPUT_HW_CLASSIC] = clampf(kpadStatus.classic.leftStick.y, -1.0f, 1.0f);
					padData.hw_substickX[INPUT_HW_CLASSIC] = clampf(kpadStatus.classic.rightStick.x, -1.0f, 1.0f);
					padData.hw_substickY[INPUT_HW_CLASSIC] = clampf(kpadStatus.classic.rightStick.y, -1.0f, 1.0f);
				}
				else if (kpadStatus.extensionType == WPAD_EXT_NUNCHUK || kpadStatus.extensionType == WPAD_EXT_MPLUS_NUNCHUK) {
					padData.hw_connected[INPUT_HW_NUNCHUK] = true;

					padData.hw_buttons_d[INPUT_HW_NUNCHUK] = MapKPADNunchukToGeneric(kpadStatus.nunchuk.trigger);
					padData.hw_buttons_h[INPUT_HW_NUNCHUK] = MapKPADNunchukToGeneric(kpadStatus.nunchuk.hold);
					padData.hw_buttons_r[INPUT_HW_NUNCHUK] = MapKPADNunchukToGeneric(kpadStatus.nunchuk.release);

					padData.hw_stickX[INPUT_HW_NUNCHUK] = clampf(kpadStatus.nunchuk.stick.x, -1.0f, 1.0f);
					padData.hw_stickY[INPUT_HW_NUNCHUK] = clampf(kpadStatus.nunchuk.stick.y, -1.0f, 1.0f);

					padData.hw_gforceX[INPUT_HW_NUNCHUK] = kpadStatus.nunchuk.acc.x;
					padData.hw_gforceY[INPUT_HW_NUNCHUK] = kpadStatus.nunchuk.acc.y;
					padData.hw_gforceZ[INPUT_HW_NUNCHUK] = kpadStatus.nunchuk.acc.z;
				}
			}

			// Remember this frame's held/analog state per profile so a later
			// tick with no new packet (still connected) can carry it forward
			CarryForwardHwProfile(kpadCache[i], padData, INPUT_HW_WIIMOTE);
			CarryForwardHwProfile(kpadCache[i], padData, INPUT_HW_NUNCHUK);
			CarryForwardHwProfile(kpadCache[i], padData, INPUT_HW_CLASSIC);
			CarryForwardHwProfile(kpadCache[i], padData, INPUT_HW_WUPC);
		} else if (kpadError == KPAD_ERROR_NO_SAMPLES || kpadError == KPAD_ERROR_BUSY) {
			// No new packet arrived this tick, but the Wiimote hasn't been reported disconnected either
			CarryForwardHwProfile(padData, kpadCache[i], INPUT_HW_WIIMOTE);
			CarryForwardHwProfile(padData, kpadCache[i], INPUT_HW_NUNCHUK);
			CarryForwardHwProfile(padData, kpadCache[i], INPUT_HW_CLASSIC);
			CarryForwardHwProfile(padData, kpadCache[i], INPUT_HW_WUPC);

			if (kpadCache[i].hw_connected[INPUT_HW_WIIMOTE]) {
				padData.battery_level = kpadCache[i].battery_level;

				// Carry the IR cursor forward too
				if (!padData.validPointer && kpadCache[i].validPointer) {
					padData.validPointer = true;
					padData.isTouch = false;
					padData.cursor_x = kpadCache[i].cursor_x;
					padData.cursor_y = kpadCache[i].cursor_y;
					padData.cursor_angle = kpadCache[i].cursor_angle;
				}
			}
		} else {
			// A real error - treat as genuinely disconnected
			kpadCache[i] = InputPadData();
			irSmoothInit[i] = false;
			controller[i]->setSideways(false);
		}

		// USB mouse, on channel 0: its own hardware profile for the buttons, and the pointer like the
		// Wiimote IR's while it is being used. A platform without a mouse reports not connected.
		if (i == 0)
			mousePointer.apply(platform->getMouse(), platform->getVideo()->getDeltaTime(), screenWidth, screenHeight, padData);

		// Merge Aggregate State
		for (uint32_t hw = 0; hw < INPUT_HW_MAX; hw++) {
			if (!padData.hw_connected[hw]) continue;

			padData.buttons_d |= padData.hw_buttons_d[hw];
			padData.buttons_h |= padData.hw_buttons_h[hw];
			padData.buttons_r |= padData.hw_buttons_r[hw];

			if (std::abs(padData.hw_stickX[hw]) > std::abs(padData.stickX))          padData.stickX = padData.hw_stickX[hw];
			if (std::abs(padData.hw_stickY[hw]) > std::abs(padData.stickY))          padData.stickY = padData.hw_stickY[hw];
			if (std::abs(padData.hw_substickX[hw]) > std::abs(padData.substickX))    padData.substickX = padData.hw_substickX[hw];
			if (std::abs(padData.hw_substickY[hw]) > std::abs(padData.substickY))    padData.substickY = padData.hw_substickY[hw];
			if (std::abs(padData.hw_gforceX[hw]) > std::abs(padData.gforceX))        padData.gforceX = padData.hw_gforceX[hw];
			if (std::abs(padData.hw_gforceY[hw]) > std::abs(padData.gforceY))        padData.gforceY = padData.hw_gforceY[hw];
			if (std::abs(padData.hw_gforceZ[hw]) > std::abs(padData.gforceZ))        padData.gforceZ = padData.hw_gforceZ[hw];
			if (std::abs(padData.hw_pitch[hw]) > std::abs(padData.pitch))            padData.pitch = padData.hw_pitch[hw];
			if (std::abs(padData.hw_roll[hw]) > std::abs(padData.roll))              padData.roll = padData.hw_roll[hw];
			if (std::abs(padData.hw_yaw[hw]) > std::abs(padData.yaw))                padData.yaw = padData.hw_yaw[hw];
		}

		// Update logical controller state
		controller[i]->update(padData, platform->getVideo()->getDeltaTime());

		// Menu (hover) rumble: a short tick with an enforced silent gap afterward
		static constexpr int kMenuRumbleOnFrames = 2;   // ~33ms motor-on burst
		static constexpr int kMenuRumbleGapFrames = 6;  // ~100ms enforced silence after a tick

		if (rumbleRequest[i]) {
			rumbleRequest[i] = false;
			if (menuRumbleFrames[i] == 0 && menuRumbleGapFrames[i] == 0) {
				menuRumbleFrames[i] = kMenuRumbleOnFrames;
			}
		}

		bool wantRumble = menuRumbleFrames[i] > 0;
		bool doRumble = wantRumble && isRumbleEnabled();

		// A recognized touch tap: one frame of the lightest pulse, with its own short gap. Only on the device that was touched.
		static constexpr int kTapOnFrames = 1;
		static constexpr int kTapGapFrames = 3;
		if (tapPending[i]) {
			tapPending[i] = false;
			if (tapFrames[i] == 0 && tapGapFrames[i] == 0) {
				tapFrames[i] = kTapOnFrames;
				tapActiveHw[i] = tapTargetHw[i];
			}
		}
		const bool tapOn = tapFrames[i] > 0 && isRumbleEnabled();
		if (tapFrames[i] > 0) {
			tapFrames[i]--;
			if (tapFrames[i] == 0) tapGapFrames[i] = kTapGapFrames;
		} else if (tapGapFrames[i] > 0) {
			tapGapFrames[i]--;
		}
		const bool tapOnGamePad = tapOn && (tapActiveHw[i] == INPUT_HW_DRC || tapActiveHw[i] == INPUT_HW_MAX);
		const bool tapOnWiimote = tapOn && tapActiveHw[i] != INPUT_HW_DRC;

		if (menuRumbleFrames[i] > 0) {
			menuRumbleFrames[i]--;
			if (menuRumbleFrames[i] == 0) menuRumbleGapFrames[i] = kMenuRumbleGapFrames;
		} else if (menuRumbleGapFrames[i] > 0) {
			menuRumbleGapFrames[i]--;
		}

		if (padData.hw_connected[INPUT_HW_WIIMOTE] || padData.hw_connected[INPUT_HW_WUPC]) {
			WPADControlMotor((WPADChan)i, (doRumble || tapOnWiimote) ? TRUE : FALSE);
		}
		if (i == 0) {
			if (doRumble && padData.hw_connected[INPUT_HW_DRC]) {
				VPADControlMotor(VPAD_CHAN_0, vpadRumblePattern, sizeof(vpadRumblePattern));
			} else if (tapOnGamePad && padData.hw_connected[INPUT_HW_DRC]) {
				VPADControlMotor(VPAD_CHAN_0, vpadTapPattern, sizeof(vpadTapPattern));
			} else {
				VPADStopMotor(VPAD_CHAN_0);
			}
		}
	}
}
