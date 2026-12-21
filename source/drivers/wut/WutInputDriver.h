/****************************************************************************
 * Platform Abstraction Layer (WUT driver)
 * Daryl Borth 2026
 * WutInputDriver.h
 ***************************************************************************/
#pragma once

#include "../InputDriver.h"
#include "../MousePointer.h"
#include "../InputData.h"
#include "../InputTouch.h"
#include "../OneEuroFilter.h"

//!Wii U InputDriver: VPAD for the GamePad (stick, buttons, and touch,
//!channel 0 only) plus KPAD/WPAD for up to 4 Wiimotes/Nunchuks/Classic/
//!Pro Controllers. GamePad touch is reported as a TouchPoint (the
//!InputController turns it into taps and drags); IR pointer position is
//!smoothed to counter KPADReadEx sampling faster/noisier than the UI update rate.
class WutInputDriver : public InputDriver {
	public:
		WutInputDriver();
		~WutInputDriver() override;

		void init() override;
		void shutdown() override;
		void update() override;
		void setRumble(int channel, bool rumble) override;
		void pulse(int channel, Haptic kind, uint32_t sourceHw = INPUT_HW_MAX) override;

		//!Opens the Wii U system HOME-button overlay on demand. HOME itself is reported
		//!to the app as INPUT_BTN_HOME and is not handled by the OS.
		void openHomeButtonOverlay();

	protected:
		void stopAllRumble() override;

	private:
		bool rumbleRequest[4];
		int menuRumbleFrames[4];     // frames left in the current menu "tick" (0 = idle)
		int menuRumbleGapFrames[4];  // frames left in the enforced silent gap after a tick

		bool tapPending[4];
		uint32_t tapTargetHw[4];     // which device the pending tap is for (INPUT_HW_DRC: the GamePad only; INPUT_HW_MAX: all)
		uint32_t tapActiveHw[4];     // ... and the one being pulsed now
		int tapFrames[4];            // frames left in the current tap pulse (0 = idle)
		int tapGapFrames[4];         // frames left in the quiet gap after a tap pulse

		TouchTracker drcTouchTracker;
		uint8_t drcLastRawBattery; // last raw VPAD battery value seen, logged when it changes

		// IR pointer smoothing (per Wiimote channel). One Euro Filter adapts
		// its own smoothing strength to pointer speed each frame, so unlike
		// a fixed-alpha EMA there's no single constant to tune - see
		// OneEuroFilter.h for what minCutoff/beta below actually control.
		OneEuroFilter irFilterX[4];
		OneEuroFilter irFilterY[4];
		bool irSmoothInit[4];
		MousePointer mousePointer; //!< the USB mouse as a pointer on channel 0 (see Platform::getMouse())

		// VPADRead()/KPADReadEx() only report *new* wireless packets
		// These caches hold the last known held/analog state per source so a
		// "no new packet yet" tick can carry it forward
		InputPadData drcCache;      // GamePad (VPAD), channel 0 only
		InputPadData kpadCache[4];  // Wiimote/Nunchuk/Classic/Pro, per channel
};
