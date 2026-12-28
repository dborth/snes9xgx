// Host test for source/gamedb.cpp: make -C test/unit
#include <assert.h>
#include <stdio.h>

#include "../../source/gamedb.cpp"

static void expect(const char * game, uint32_t crc, int players, int pads, GameDevice device, int port)
{
	const GameDbRecord p = GameDbLookup(crc);
	if(p.players != players || p.padPorts != pads || p.device != device || p.devicePort != port)
	{
		printf("FAIL %s (%08X): got %d players, %d pads, device %d, port %d\n", game, (unsigned)crc,
			p.players, p.padPorts, (int)p.device, p.devicePort);
		assert(false);
	}
}

int main()
{
	const size_t count = std::end(gameDbEntries) - std::begin(gameDbEntries);
	const size_t profiles = std::end(gameDbProfiles) - std::begin(gameDbProfiles);

	for(size_t i = 0; i < count; i++)
	{
		assert((gameDbEntries[i] & 0xFF) < profiles);
		assert(i == 0 || (gameDbEntries[i - 1] >> 8) < (gameDbEntries[i] >> 8));
	}
	assert(std::is_sorted(std::begin(gameDbDefaults), std::end(gameDbDefaults)));
	for(uint32_t crc : gameDbDefaults)
		if(crc) expect("colliding default", crc, 0, 2, GameDevice::Pad, 0);

	expect("Super Mario World (USA)", 0xB19ED489, 0, 2, GameDevice::Pad, 0);
	expect("Mario Paint (Japan, USA) (En)", 0x38C9626C, 1, 1, GameDevice::Mouse, 1);
	expect("Super Scope 6 (USA)", 0xB141EA99, 1, 1, GameDevice::SuperScope, 2);
	expect("Super Bomberman (USA)", 0x63A8E2C6, 4, 4, GameDevice::Pad, 0);
	expect("Lethal Enforcers (USA)", 0x5AFF8CD5, 2, 2, GameDevice::Justifier, 2);
	expect("Jurassic Park (USA)", 0x77540CB9, 1, 1, GameDevice::Mouse, 2);
	expect("Monopoly (USA)", 0xD6DA408E, 8, 2, GameDevice::Pad, 0);
	expect("F-Zero (USA)", 0xAA0E31DE, 1, 1, GameDevice::Pad, 0);
	expect("unknown ROM", 0x00000000, 0, 2, GameDevice::Pad, 0);
	expect("unknown ROM", 0xFFFFFFFF, 0, 2, GameDevice::Pad, 0);

	printf("gamedb: %u entries OK\n", (unsigned)count);
	return 0;
}
