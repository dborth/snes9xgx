/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxMouseDriver.h
 *
 * USB mouse through the system's HID service (libnx hidGetMouseStates()),
 * which handles the USB side itself. See drivers/MouseDriver.h for the
 * contract.
 ***************************************************************************/
#pragma once
#include "NxSwitch.h"
#include "../MouseDriver.h"

//!Switch MouseDriver. The system keeps a ring of the last 17 mouse samples in
//!shared memory, each with the motion since the one before it and the buttons
//!held; poll() turns the ones it has not seen yet into events, oldest first.
//!\ingroup grp_nx
class NxMouseDriver : public MouseDriver
{
	public:
		void init() override;
		void shutdown() override;
		bool poll(MouseEvent & out) override;
		bool isConnected() const override;

	private:
		//! The depth of the system's ring of mouse samples
		static const int kMaxStates = 17;

		//! Turns the samples that are new since the last call into pending events
		void fetch();

		bool initialized = false;
		u64 lastSampling = 0;       //!< sampling number of the newest sample already taken

		MouseEvent pending[kMaxStates];
		int pendingPos = 0;
		int pendingCount = 0;
};
