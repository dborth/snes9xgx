/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlInputAssign.h
 *
 * Which gamepad is the handheld's own, and which channel each pad takes.
 * Header only and free of SDL, so it can be tested on a host.
 ***************************************************************************/
#pragma once
#include <cstdint>
#include <cstring>

namespace SdlInputAssign {

//!Valve's vendor ID. Steam, and InputPlumber on other handheld systems, present a handheld's own controls to
//!the game as a Steam Deck-style controller under it, with a product ID that names the handheld.
static const uint16_t kValveVendor = 0x28de;

//!What a product ID needs besides the vendor to count as a handheld's own controls
enum class Guard : uint8_t {
	None,       //!< the ID names one handheld model: nothing else makes it an external pad
	ValveBoard, //!< a Steam Deck controller can also be presented for a pad on any machine: the machine must be Valve's
	HasBattery  //!< the generic handheld ID is also used for unknown models: the machine must run on a battery
};

struct HandheldId {
	uint16_t pid;
	Guard guard;
	const char * name;
};

//!InputPlumber's Steam Deck target
//!Exact IDs only, never a range: Valve's own pads sit near these numbers.
static const HandheldId kHandhelds[] = {
	{ 0x1205, Guard::ValveBoard, "Steam Deck" },
	{ 0x12f0, Guard::HasBattery, "Generic handheld" },
	{ 0x12fa, Guard::None,       "MSI Claw" },
	{ 0x12fb, Guard::None,       "Lenovo Legion Go 2" },
	{ 0x12fc, Guard::None,       "Zotac Zone" },
	{ 0x12fd, Guard::None,       "ASUS ROG Ally" },
	{ 0x12fe, Guard::None,       "Lenovo Legion Go" },
	{ 0x12ff, Guard::None,       "Lenovo Legion Go S" },
};

//!True if a pad with this vendor and product ID is the handheld's own controls.
//!Under Steam Input these are the IDs of the device behind Steam's virtual pad (Steam's info file), which is
//!what SDL reports. \param boardVendor the machine's DMI vendor ("Valve" on a Steam Deck), or null if unknown
//!\param onBattery the machine has a battery
static inline bool IsHandheld(uint16_t vendor, uint16_t product, const char * boardVendor, bool onBattery)
{
	if(vendor != kValveVendor)
		return false;
	for(const HandheldId & h : kHandhelds)
	{
		if(h.pid != product)
			continue;
		switch(h.guard)
		{
			case Guard::None:       return true;
			case Guard::ValveBoard: return boardVendor && std::strcmp(boardVendor, "Valve") == 0;
			case Guard::HasBattery: return onBattery;
		}
	}
	return false;
}

//!Who is on which channel. The handheld's own controls are never a player: they ride on channel 0, next to
//!whatever external pad has it. External pads keep their channel for as long as they are connected, and a
//!pad that comes later takes the lowest free one, so nothing is renumbered while a game is running.
//!Pads are identified by whatever number the caller likes (SDL's joystick ID).
template <int Channels>
class ChannelAssigner {
	public:
		ChannelAssigner() { clear(); }

		void clear()
		{
			for(int i = 0; i < Channels; i++)
				external[i] = 0;
			handheldId = 0;
		}

		//!\return the channel the external pad took, the one it already has, or -1 if every channel is taken
		int addExternal(uint32_t id)
		{
			const int have = channelOfExternal(id);
			if(have >= 0)
				return have;
			for(int i = 0; i < Channels; i++)
			{
				if(external[i] == 0)
				{
					external[i] = id;
					return i;
				}
			}
			return -1;
		}

		//!\return the channel the pad was on, or -1
		int removeExternal(uint32_t id)
		{
			const int ch = channelOfExternal(id);
			if(ch >= 0)
				external[ch] = 0;
			return ch;
		}

		//!The handheld's own controls. Only one pad can be them: a second one is left to the caller to treat as external.
		//!\return true if this pad is now (or already was) the handheld's
		bool setHandheld(uint32_t id)
		{
			if(handheldId == 0 || handheldId == id)
			{
				handheldId = id;
				return true;
			}
			return false;
		}

		bool removeHandheld(uint32_t id)
		{
			if(handheldId != id)
				return false;
			handheldId = 0;
			return true;
		}

		int channelOfExternal(uint32_t id) const
		{
			for(int i = 0; i < Channels; i++)
				if(external[i] == id && id != 0)
					return i;
			return -1;
		}

		uint32_t externalOn(int channel) const { return external[channel]; }
		uint32_t handheld() const { return handheldId; }
		bool isHandheld(uint32_t id) const { return id != 0 && handheldId == id; }

	private:
		uint32_t external[Channels];
		uint32_t handheldId;
};

} // namespace SdlInputAssign
