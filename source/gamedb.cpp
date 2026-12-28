/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * gamedb.cpp
 ***************************************************************************/

#include "gamedb.h"

#include <algorithm>
#include <iterator>

#include "gamedb_data.h"

GameProfile GameDbLookup(uint32_t crc)
{
	if(std::binary_search(std::begin(gameDbDefaults), std::end(gameDbDefaults), crc))
		return GAME_PROFILE_DEFAULT;

	const uint32_t key = crc & 0xFFFFFF00u;
	const uint32_t * entry = std::lower_bound(std::begin(gameDbEntries), std::end(gameDbEntries), key);

	if(entry == std::end(gameDbEntries) || (*entry & 0xFFFFFF00u) != key)
		return GAME_PROFILE_DEFAULT;

	return gameDbProfiles[*entry & 0xFF];
}
