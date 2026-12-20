/****************************************************************************
 * Platform Abstraction Layer
 * Daryl Borth 2026
 * InputDriver.h
 *
 * Platform input backend GuiElements delegate to.
 * Exactly one driver implements this and assigns the single global instance.
 ***************************************************************************/
#pragma once

#include <cstdint>
#include "InputData.h"

//!The kinds of haptic feedback the menu asks for
enum class Haptic {
	Hover,  //!< the pointer moved onto something (a short tick)
	Tap     //!< a touch tap was recognized: the lightest pulse the hardware can give
};

enum {
	WIIMOTE_ORIENTATION_VERTICAL = 0,
	WIIMOTE_ORIENTATION_HORIZONTAL,
	WIIMOTE_ORIENTATION_LENGTH
};

class InputDriver
{
	public:
		virtual ~InputDriver() = default;
		
		virtual void init() = 0;
		virtual void shutdown() = 0;
		
		//! Polls the hardware and dispatches InputPadData payloads
		virtual void update() = 0;
		
		//! Requests a rumble event on the specified controller channel
		virtual void setRumble(int channel, bool rumble) = 0;

		//! Requests a haptic pulse. \param sourceHw the hardware profile whose screen was touched (INPUT_HW_DRC), so
		//! only that device vibrates; INPUT_HW_MAX means every device of the channel. The default is the plain
		//! rumble tick, which is all a motor that is only on or off (Wiimote, GameCube pad) can do.
		virtual void pulse(int channel, Haptic kind, uint32_t sourceHw = INPUT_HW_MAX)
		{
			(void)kind;
			(void)sourceHw;
			setRumble(channel, true);
		}
		
		//! The USB controller to show on the controller status strip (none on platforms without USB controllers)
		virtual InputUsbStatus getUsbStatus() { return InputUsbStatus(); }

		//! One line describing the state of each USB controller driver, for the credits screen (empty where there are none)
		virtual const char * getUsbControllerInfo() { return ""; }

		void setRumbleEnabled(bool enabled) { rumbleEnabled = enabled; }
		bool isRumbleEnabled() const { return rumbleEnabled && !rumbleHalted; }
		void haltRumble() { rumbleHalted = true; stopAllRumble(); }
		void setWiimoteOrientation(int orientation) { wiimoteOrientation = orientation; }
		int getWiimoteOrientation() const { return wiimoteOrientation; }
	
	protected:
		//! Stops every motor on every channel and clears all pending rumble state
		virtual void stopAllRumble() = 0;

		bool rumbleEnabled = true;
		bool rumbleHalted = false;
		int wiimoteOrientation = WIIMOTE_ORIENTATION_VERTICAL;
};
