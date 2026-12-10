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
#include <algorithm>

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

	//!Where the selection goes after one step of input. dx and dy are -1, 0 or 1 (left/right, up/down).
	//!A flow moves one cover for any direction; a grid moves a cell sideways and a row up or down.
	//!Nothing moves past the first or last entry, except that down in a grid from a row above the last
	//!one ends on the last entry (the row below is short).
	static inline int NextSelection(bool grid, int columns, int selected, int total, int dx, int dy)
	{
		if(total <= 0)
			return selected;
		int flowStep = dx + dy; // a flow moves one cover, even for diagonal input
		if(flowStep > 1) flowStep = 1;
		if(flowStep < -1) flowStep = -1;
		const int step = grid ? dx + dy * columns : flowStep;
		if(step == 0)
			return selected;
		const int target = selected + step;
		if(target < 0)
			return selected;
		if(target > total - 1)
		{
			if(grid && dy > 0 && columns > 0 && selected / columns < (total - 1) / columns)
				return total - 1;
			return selected;
		}
		return target;
	}

	//!The entry a pointer at x selects when dragging along a track (trackLeft, trackWidth): the ends are the
	//!first and last entries, and a pointer past either end stays on it.
	static inline int TrackIndex(int x, int trackLeft, int trackWidth, int total)
	{
		if(total <= 1 || trackWidth <= 0)
			return 0;
		float fraction = (float)(x - trackLeft) / (float)trackWidth;
		fraction = std::min(1.0f, std::max(0.0f, fraction));
		return (int)std::floor(fraction * (float)(total - 1) + 0.5f);
	}

	//!The "up" arrow of the Up One Level tile: a head over a shaft, sized from the tile
	struct UpArrowShape
	{
		int headWidth, headHeight, shaftWidth, shaftHeight;
		int height() const { return headHeight + shaftHeight; }
	};

	static inline UpArrowShape UpArrow(int boxWidth, int boxHeight)
	{
		int size = std::min(boxWidth, boxHeight) * 55 / 100;
		if(size < 8) size = 8;
		UpArrowShape a;
		a.headWidth = size;
		a.headHeight = size * 55 / 100;
		a.shaftWidth = size * 30 / 100;
		a.shaftHeight = size * 55 / 100;
		return a;
	}
}
