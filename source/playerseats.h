/****************************************************************************
 * playerseats.h
 *
 * Which player each controller channel is. playerMapping[channel] is the
 * player (0-3). No two channels ever hold the same player. The Wii U GamePad
 * is not part of this: it is always Player 1, whatever channel 1 is set to.
 * In a single-player game every controller is Player 1.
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

//!The player a piece of hardware on `channel` plays as, in a game with `places` players
inline int PlayerFor(int channel, bool isGamePad, int places)
{
	return (places < 2 || isGamePad) ? 0 : playerMapping[channel];
}

//!Whether the controller on `channel` may become player `to`. Player 1 is never left without a controller:
//!without a GamePad, the controller playing as Player 1 can only swap with another one
inline bool CanMove(int channel, int to, int places, const bool connected[COUNT], bool gamePad)
{
	if(places < 2 || to < 0 || to >= places || !connected[channel] || to == playerMapping[channel])
		return false;
	if(playerMapping[channel] != 0 || gamePad)
		return true;
	const int other = ChannelFor(to);
	return other >= 0 && connected[other];
}

//!Makes `channel` the given player. Whoever had that place takes the one it left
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
