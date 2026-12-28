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
#include "gamedb.h"

static GameProfile profile;
static bool overridden = false;
static int bundleController = -1; //!< what a bundle's settings chose for its one game

static GameProfile Lookup(uint32_t crc)
{
	const GameDbRecord record = GameDbLookup(crc);
	GameProfile game;
	game.players = record.players;

	switch(record.device)
	{
		case GameDevice::Mouse: game.controller = record.devicePort == 2 ? CTRL_MOUSE_PORT2 : CTRL_MOUSE; break;
		case GameDevice::SuperScope: game.controller = CTRL_SCOPE; break;
		case GameDevice::Justifier: game.controller = CTRL_JUST; break;
		default:
			// by the list, never the player count: many 3+ player games pass one pad around
			if(record.padPorts == 4)
			{
				game.controller = CTRL_PAD4;
				game.multitap = true;
			}
			break;
	}
	return game;
}

void GameProfile_Load(uint32_t crc)
{
	// a bundle's settings say what its one game uses: keep that before it is changed
	if(Bundle_Active() && bundleController < 0)
		bundleController = EmuSettings.controller;

	profile = Lookup(crc);
	PlayerSeats::Reset();
	GameProfile_UseDetected();
}

int GameProfile_DetectedController()
{
	if(profile.controller >= 0)
		return profile.controller;
	return bundleController >= 0 ? bundleController : CTRL_PAD2;
}

void GameProfile_SetController(int ctrl)
{
	EmuSettings.controller = ctrl;
	overridden = true;
}

void GameProfile_UseDetected()
{
	EmuSettings.controller = GameProfile_DetectedController();
	overridden = false;
}

bool GameProfile_IsOverridden() { return overridden; }

//!How many player places the emulated controller gives
static int PlacesFor(int controller)
{
	switch(controller)
	{
		case CTRL_PAD4: return 4;
		case CTRL_SCOPE:		// one pad, in port 1, and the same player aims
		case CTRL_MOUSE_PORT2:	// one pad, in port 1, and the same player has the mouse
			return 1;
		default: return 2;
	}
}

PlayersSetup GameProfile_PlayersSetup()
{
	const int most = PlacesFor(EmuSettings.controller);
	// a Multitap game whose count in the data is low still gets every place
	const bool counted = profile.players > 0 && !(profile.multitap && profile.players < 3);
	PlayersSetup setup;
	setup.places = counted ? std::min(profile.players, most) : most;
	if(profile.multitap && EmuSettings.controller == CTRL_PAD2)
	{
		setup.notice = "Players 3 and 4 need the Multitap.";
		setup.action = "Turn on";
	}
	return setup;
}

void GameProfile_ApplyAction()
{
	GameProfile_SetController(CTRL_PAD4);
}
