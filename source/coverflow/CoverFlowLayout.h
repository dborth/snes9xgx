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

	// ---- Cover Flow in 3D ----
	// Covers are flat panels in a row, turned about their vertical axis and seen through a simple
	// perspective camera. A cover is drawn as a few vertical strips: each strip is a quad with its
	// corners projected, and its own piece of the texture, which keeps the picture from bending along
	// the diagonal the way one big warped quad would.

	static const float FLOW3D_NEAR = 150.0f;		//!< middle of the selected cover to the middle of its neighbour
	static const float FLOW3D_STEP = 34.0f;			//!< each cover after that, further out
	static const float FLOW3D_ANGLE = 58.0f;		//!< how far the others are turned, in degrees
	static const float FLOW3D_DEPTH = 70.0f;		//!< and how far they are pushed back
	static const float FLOW3D_FOCAL = 480.0f;		//!< camera distance: smaller is stronger perspective
	static const float FLOW3D_VISIBLE = 3.5f;		//!< covers further than this from the middle are not drawn

	struct Pose
	{
		float x;		//!< middle of the cover, from the middle of the row (before perspective)
		float angle;	//!< degrees, 0 facing the viewer; the sign is the side the cover is on
		float depth;	//!< pushed away from the viewer, in pixels
		int alpha;		//!< 0-255
	};

	//!The pose of a cover d positions from the middle (fractional while the row moves)
	static inline Pose FlowPose(float d)
	{
		const float a = std::fabs(d);
		const float side = d < 0.0f ? -1.0f : 1.0f;
		const float turn = a < 1.0f ? a : 1.0f;
		float more = a > 1.0f ? a - 1.0f : 0.0f;
		if(more > 2.0f) more = 2.0f;
		const float fade = a < 3.0f ? a : 3.0f;

		Pose p;
		p.x = side * (a <= 1.0f ? a * FLOW3D_NEAR : FLOW3D_NEAR + (a - 1.0f) * FLOW3D_STEP);
		p.angle = side * turn * FLOW3D_ANGLE;
		p.depth = turn * FLOW3D_DEPTH + more * 12.0f;
		p.alpha = 255 - (int)(fade * 40.0f);
		return p;
	}

	struct Point { float x, y; };
	struct Quad { Point p[4]; };	//!< top left, top right, bottom right, bottom left

	//!Projects the point (u, v) of a panel to the screen. u runs 0..1 across the panel, and
	//!vFromFloor is the height above the floor the cover stands on, in pixels (0 = its bottom edge,
	//!negative = below it: that is where the reflection is). The panel is width x height pixels and
	//!stands on floorY; centerX is the middle of the row. The camera looks at the middle of the
	//!tallest cover (boxHeight), so covers shorter than the box still stand on the same floor.
	static inline Point FlowProject(const Pose & pose, float u, float vFromFloor, float width, float boxHeight, float centerX, float floorY)
	{
		const float angle = pose.angle * 3.14159265f / 180.0f;
		const float c = std::cos(angle), s = std::sin(std::fabs(angle));
		const float lx = (u - 0.5f) * width;
		// The edge toward the middle of the row is the one turned away
		const float away = angle < 0.0f ? lx * s : (angle > 0.0f ? -lx * s : 0.0f);
		const float k = FLOW3D_FOCAL / (FLOW3D_FOCAL + away + pose.depth);
		Point out;
		out.x = centerX + (pose.x + lx * c) * k;
		// the camera is level with the middle of the box
		const float up = vFromFloor - boxHeight * 0.5f;
		out.y = floorY - boxHeight * 0.5f - up * k;
		return out;
	}

	//!The strip of a cover from u0 to u1 (0..1), standing on the floor: its corners on screen
	static inline Quad FlowStrip(const Pose & pose, float u0, float u1, float width, float height, float boxHeight, float centerX, float floorY)
	{
		Quad q;
		q.p[0] = FlowProject(pose, u0, height, width, boxHeight, centerX, floorY);
		q.p[1] = FlowProject(pose, u1, height, width, boxHeight, centerX, floorY);
		q.p[2] = FlowProject(pose, u1, 0.0f, width, boxHeight, centerX, floorY);
		q.p[3] = FlowProject(pose, u0, 0.0f, width, boxHeight, centerX, floorY);
		return q;
	}

	//!The mirror image of a strip below the floor: its top is the floor, and it reaches down reflectHeight
	//!pixels (the cover's lowest reflectHeight pixels, upside down)
	static inline Quad FlowReflection(const Pose & pose, float u0, float u1, float width, float reflectHeight, float boxHeight, float centerX, float floorY)
	{
		Quad q;
		q.p[0] = FlowProject(pose, u0, 0.0f, width, boxHeight, centerX, floorY);
		q.p[1] = FlowProject(pose, u1, 0.0f, width, boxHeight, centerX, floorY);
		q.p[2] = FlowProject(pose, u1, -reflectHeight, width, boxHeight, centerX, floorY);
		q.p[3] = FlowProject(pose, u0, -reflectHeight, width, boxHeight, centerX, floorY);
		return q;
	}

	//!How many strips a cover this far from the middle is cut into: the middle ones are seen largest
	static inline int FlowStrips(float d)
	{
		return std::fabs(d) < 1.5f ? 6 : 4;
	}

	// ---- grid scroll bar ----

	//!The grid row a pointer at y points at on a vertical track: the ends are the first and last row
	static inline int GridRowFromTrack(int y, int trackTop, int trackHeight, int rowsTotal)
	{
		if(rowsTotal <= 1 || trackHeight <= 0)
			return 0;
		float fraction = (float)(y - trackTop) / (float)trackHeight;
		fraction = std::min(1.0f, std::max(0.0f, fraction));
		return (int)std::floor(fraction * (float)(rowsTotal - 1) + 0.5f);
	}

	//!The entry to select when going to a grid row: the one in the same column as selected,
	//!or the last entry if that row is shorter
	static inline int GridIndexForRow(int row, int selected, int columns, int total)
	{
		if(total <= 0 || columns <= 0)
			return 0;
		const int column = selected > 0 ? selected % columns : 0;
		int index = row * columns + column;
		if(index > total - 1) index = total - 1;
		if(index < 0) index = 0;
		return index;
	}
}
