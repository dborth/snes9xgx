/****************************************************************************
 * gameprofile.cpp
 *
 * See gameprofile.h.
 ***************************************************************************/
#include <algorithm>

#include "snes9xgx.h"
#include "bundle.h"
#include "preferences.h"
#include "playerseats.h"
#include "gameprofile.h"

static GameProfile profile;

//!Looks the game up. There is no database yet: every game is unknown
static GameProfile Lookup(uint32_t crc)
{
	(void)crc;
	return GameProfile();
}

void GameProfile_Load(uint32_t crc)
{
	profile = Lookup(crc);
	PlayerSeats::Reset();

	if(profile.controller >= 0)
		EmuSettings.controller = profile.controller;
	else if(!Bundle_Active()) // a bundle's settings say what its one game uses
		EmuSettings.controller = profile.players > 2 ? CTRL_PAD4 : CTRL_PAD2;
}

PlayersSetup GameProfile_PlayersSetup()
{
	const int most = EmuSettings.controller == CTRL_PAD4 ? 4 : 2;
	PlayersSetup setup;
	setup.places = profile.players > 0 ? std::min(profile.players, most) : most;
	if(profile.players > 2 && EmuSettings.controller == CTRL_PAD2)
	{
		setup.notice = "Players 3 and 4 need the Multitap.";
		setup.action = "Turn on";
	}
	return setup;
}

void GameProfile_ApplyAction()
{
	EmuSettings.controller = CTRL_PAD4;
}
