/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * GuiScroll.h
 *
 * The arithmetic of scrolling by touch, as plain functions with no GUI or
 * console dependency, so it can be unit tested on a PC: coasting after a
 * fling, and where a scrollbar's thumb sits for a row and the other way round.
 ***************************************************************************/
#pragma once

#include <cmath>
#include <algorithm>

namespace GuiScroll
{
	static const float FLING_FRICTION = 3.0f;	//!< speed lost per second (exponential): bigger stops sooner
	static const float ROW_FLING_MAX = 40.0f;	//!< fastest fling of a list, rows per second
	static const float ROW_FLING_STOP = 1.5f;	//!< below this a list fling is over

	//!One frame of coasting: the position moves by the velocity, which then decays. It stops dead at either
	//!end (lo, hi). \return true while it is still moving at stopSpeed or faster
	static inline bool Coast(float & position, float & velocity, float seconds, float lo, float hi, float stopSpeed)
	{
		position += velocity * seconds;
		velocity *= std::exp(-FLING_FRICTION * seconds);
		if(position < lo || position > hi)
		{
			position = position < lo ? lo : hi;
			velocity = 0.0f;
		}
		return std::fabs(velocity) >= stopSpeed;
	}

	//!The first row shown, as a position that can be between rows, for a finger that has moved fingerTravel pixels
	//!down since the drag began at anchor (content follows the finger, so moving down shows earlier rows).
	//!Held to the rows there are: rowsTotal - rowsVisible is the last first row.
	static inline float DragRow(float anchor, float fingerTravel, float rowPitch, int rowsTotal, int rowsVisible)
	{
		const float last = rowsTotal > rowsVisible ? (float)(rowsTotal - rowsVisible) : 0.0f;
		const float v = anchor - (rowPitch > 0.0f ? fingerTravel / rowPitch : 0.0f);
		return std::min(last, std::max(0.0f, v));
	}

	//!A list's speed in rows per second for a finger that let go at fingerSpeed pixels per second (down is positive)
	static inline float RowFlingVelocity(float fingerSpeed, float rowPitch)
	{
		const float v = rowPitch > 0.0f ? -fingerSpeed / rowPitch : 0.0f;
		return std::min(ROW_FLING_MAX, std::max(-ROW_FLING_MAX, v));
	}

	//!Where a thumb of thumbHeight sits on a track (offset from its top, 0 to travel) when its middle is under y
	static inline int ThumbPos(float y, int trackTop, int thumbHeight, int travel)
	{
		const int pos = (int)(y - (float)(trackTop + thumbHeight / 2));
		return std::min(travel, std::max(0, pos));
	}

	//!The first row that goes with a thumb at pos (0 to travel)
	static inline int FirstRowForThumb(int pos, int travel, int rowsTotal, int rowsVisible)
	{
		if(travel <= 0 || rowsTotal <= rowsVisible)
			return 0;
		return (pos * (rowsTotal - rowsVisible) + travel / 2) / travel;
	}
}
