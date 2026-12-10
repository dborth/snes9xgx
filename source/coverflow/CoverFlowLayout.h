/****************************************************************************
 * Snes9x GX
 *
 * CoverFlowLayout.h
 *
 * The arithmetic behind the Cover Flow and Grid views as plain functions with
 * no GUI or console dependency, so it can be unit tested on a PC.
 ***************************************************************************/
#pragma once

#include <cmath>

namespace CoverFlowLayout
{
	// Cover Flow: the selected cover is in the middle at full size; the others sit beside it,
	// narrower and shorter and fading out, so the row reads as turned away from the viewer.
	static const float FLOW_NEAR = 118.0f;	//!< middle of the selected cover to the middle of its neighbour
	static const float FLOW_STEP = 46.0f;	//!< each cover after that, further out
	static const float FLOW_VISIBLE = 3.5f;	//!< covers further than this from the middle are not drawn

	struct Slot
	{
		float x;		//!< offset of the cover's middle from the middle of the row, in pixels
		float scaleX;
		float scaleY;
		int alpha;		//!< 0-255
	};

	//!The place of a cover d positions from the middle (fractional while the row is moving)
	static inline Slot FlowSlot(float d)
	{
		const float a = std::fabs(d);
		const float sign = d < 0.0f ? -1.0f : 1.0f;
		const float near = a < 1.0f ? a : 1.0f;				// 0..1 over the first step out
		float far = a > 1.0f ? a - 1.0f : 0.0f;				// then 0..2 over the next two
		if(far > 2.0f) far = 2.0f;
		const float fade = a < 3.0f ? a : 3.0f;

		Slot s;
		s.x = sign * (a <= 1.0f ? a * FLOW_NEAR : FLOW_NEAR + (a - 1.0f) * FLOW_STEP);
		s.scaleX = 1.0f - 0.34f * near - 0.04f * far;
		s.scaleY = 1.0f - 0.16f * near - 0.03f * far;
		s.alpha = 255 - (int)(fade * 45.0f);
		return s;
	}

	//!Moves the row's position toward the selection: a smooth glide, and a jump when the
	//!selection is far away (another folder, another tab) so the row never races through the list.
	static inline float EaseToward(float position, float target, float seconds)
	{
		const float distance = target - position;
		if(std::fabs(distance) > 8.0f)
			return target;
		float t = seconds * 14.0f;
		if(t > 1.0f) t = 1.0f;
		position += distance * t;
		return std::fabs(target - position) < 0.002f ? target : position;
	}

	//!The first visible row of a grid that scrolls by whole rows, moved as little as
	//!possible to keep the selection's row visible, and never past the last page.
	static inline int GridTopRow(int selected, int columns, int rowsVisible, int total, int topRow)
	{
		const int rowsTotal = columns > 0 ? (total + columns - 1) / columns : 0;
		const int selectedRow = columns > 0 && selected > 0 ? selected / columns : 0;
		if(selectedRow < topRow)
			topRow = selectedRow;
		else if(selectedRow >= topRow + rowsVisible)
			topRow = selectedRow - rowsVisible + 1;
		const int lastTop = rowsTotal > rowsVisible ? rowsTotal - rowsVisible : 0;
		if(topRow > lastTop) topRow = lastTop;
		if(topRow < 0) topRow = 0;
		return topRow;
	}
}
