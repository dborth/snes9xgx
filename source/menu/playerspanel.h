/****************************************************************************
 * playerspanel.h
 *
 * The Players panel of the game menu: a card for each player the game has,
 * with the controller playing as them. The GamePad is not listed: it is
 * always Player 1. The same file in all three emulators.
 ***************************************************************************/
#pragma once

class ControllerStatus;

//!What the game and its current setup allow
struct PlayersSetup
{
	int places = 4;					//!< 1 to 4
	const char * notice = nullptr;	//!< why there are fewer places than the game has (a message ID), or none
	const char * action = nullptr;	//!< the button that fixes it (a message ID)
};

#ifndef HW_DOL
//!Runs the panel over the current screen until it is closed. True when the notice's button was chosen
bool RunPlayersPanel(const PlayersSetup& setup, ControllerStatus& status);

#endif
