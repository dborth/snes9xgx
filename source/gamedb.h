/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * gamedb.h
 *
 * How many people a game is for and what it has plugged in, by ROM CRC32
 ***************************************************************************/

#pragma once
#include <stdint.h>

enum class GameDevice : uint8_t { Pad, Mouse, SuperScope, Justifier };

struct GameProfile
{
	uint8_t    players;    //!< 0 = unknown
	uint8_t    padPorts;   //!< pads the game can use: 1, 2, or 4 (multitap)
	GameDevice device;     //!< the accessory, Pad if none
	uint8_t    devicePort; //!< 1 or 2; 0 without an accessory
};

//!What an unknown game gets: two pads
constexpr GameProfile GAME_PROFILE_DEFAULT = { 0, 2, GameDevice::Pad, 0 };

//!The profile for the ROM with this CRC32 (headerless, as Memory.ROMCRC32). A game that is not
//!listed gets GAME_PROFILE_DEFAULT
GameProfile GameDbLookup(uint32_t crc);
