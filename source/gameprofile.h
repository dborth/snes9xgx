/****************************************************************************
 * gameprofile.h
 *
 * What is known about the game that was loaded, and the controller settings
 * that follow from it. They last as long as the game does: loading a game sets
 * them all again.
 ***************************************************************************/
#pragma once

#include <stdint.h>
#include "menu/playerspanel.h"

struct GameProfile
{
	int players = 0;		//!< how many the game takes; 0 when the game is not known
	int controller = -1;	//!< the CTRL_ value to emulate; -1 for the default
};

//!Call when a game has been loaded, with the CRC32 of its ROM
void GameProfile_Load(uint32_t crc);

//!The places the game has with the current setup, for the footer and the Players panel
PlayersSetup GameProfile_PlayersSetup();

//!Does what the notice of GameProfile_PlayersSetup() offers
void GameProfile_ApplyAction();
