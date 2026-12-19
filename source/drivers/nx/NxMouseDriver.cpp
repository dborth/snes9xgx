/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxMouseDriver.cpp
 ***************************************************************************/
#include "NxMouseDriver.h"

//! A sample's HidMouseButton bits as MouseButtons. The forward and back buttons are not used.
static uint8_t MapButtons(u32 buttons)
{
	uint8_t mapped = 0;
	if (buttons & HidMouseButton_Left)   mapped |= MOUSE_BTN_LEFT;
	if (buttons & HidMouseButton_Right)  mapped |= MOUSE_BTN_RIGHT;
	if (buttons & HidMouseButton_Middle) mapped |= MOUSE_BTN_MIDDLE;
	return mapped;
}

void NxMouseDriver::init()
{
	if (initialized)
		return;

	// Turns the mouse service on. Samples are only kept from here on.
	hidInitializeMouse();
	initialized = true;

	// Whatever the ring already holds is old: start from its newest sample
	HidMouseState newest;
	if (hidGetMouseStates(&newest, 1) > 0)
		lastSampling = newest.sampling_number;
}

void NxMouseDriver::shutdown()
{
	// There is no call to turn the service off again; it goes with the process
	initialized = false;
	pendingPos = pendingCount = 0;
}

bool NxMouseDriver::isConnected() const
{
	if (!initialized)
		return false;

	HidMouseState newest;
	if (hidGetMouseStates(&newest, 1) == 0)
		return false;

	return (newest.attributes & HidMouseAttribute_IsConnected) != 0;
}

void NxMouseDriver::fetch()
{
	pendingPos = pendingCount = 0;

	HidMouseState states[kMaxStates];
	const size_t total = hidGetMouseStates(states, kMaxStates);
	if (total == 0)
		return;

	// The newest sample comes first. If the ring starts over, its numbers are lower than the ones
	// already taken: take them all again rather than wait for it to catch up.
	if (states[0].sampling_number < lastSampling)
		lastSampling = 0;

	// Oldest first, so that motion and button changes happen in order
	for (size_t i = total; i-- > 0;)
	{
		const HidMouseState & s = states[i];
		if (s.sampling_number <= lastSampling)
			continue;

		// A sample taken while no mouse was attached has nothing in it
		if (!(s.attributes & HidMouseAttribute_IsConnected))
			continue;

		MouseEvent & e = pending[pendingCount++];
		e.dx = s.delta_x;
		e.dy = s.delta_y;
		e.buttons = MapButtons(s.buttons);
	}

	lastSampling = states[0].sampling_number;
}

bool NxMouseDriver::poll(MouseEvent & out)
{
	if (!initialized)
		return false;

	// Out of events: see whether the system has taken more samples. The caller loops until
	// this returns false, which is when a fetch finds nothing new.
	if (pendingPos >= pendingCount)
		fetch();

	if (pendingPos >= pendingCount)
		return false;

	out = pending[pendingPos++];
	return true;
}
