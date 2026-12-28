/****************************************************************************
 * playerseats.h
 *
 * Which player each controller channel is. playerMapping[channel] is the
 * player (0-3), or -1 for a controller that has been set to not play. No two
 * channels ever hold the same player. A player above what the game takes is
 * simply not playing, so the defaults (channel = player) suit any setup.
 *
 * The same file in all three emulators.
 ***************************************************************************/
#pragma once

extern int playerMapping[4];

namespace PlayerSeats {

const int COUNT = 4;

//!Every channel back to its own number. Done whenever a game is loaded
inline void Reset()
{
	for(int i = 0; i < COUNT; i++)
		playerMapping[i] = i;
}

//!The channel playing as `player`, or -1
inline int ChannelFor(int player)
{
	for(int i = 0; i < COUNT; i++)
		if(playerMapping[i] == player)
			return i;
	return -1;
}

//!Makes `channel` the given player (-1: not playing). Whoever had that place takes the one it left
inline void Move(int channel, int player)
{
	if(player >= 0)
	{
		const int other = ChannelFor(player);
		if(other >= 0 && other != channel)
			playerMapping[other] = playerMapping[channel];
	}
	playerMapping[channel] = player;
}

}
