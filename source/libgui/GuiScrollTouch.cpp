/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * GuiScrollTouch.cpp
 ***************************************************************************/

#include <cmath>
#include "GuiScrollTouch.h"
#include "GuiScroll.h"

// A finger is wider than a pointer: it holds the thumb from this far beside the column
#define THUMB_TOUCH_REACH 12

void GuiScrollTouch::reset()
{
	use = Use::None;
	held = false;
	swiping = false;
	flinging = false;
	velocity = 0.0f;
}

bool GuiScrollTouch::update(InputController * controller, const GuiScrollMetrics & m, int & firstRow)
{
	firstRow = m.firstRow;
	if(!controller || controller->getChannel() != 0)
		return false;

	const bool scrollable = m.rowsVisible > 0 && m.rowsTotal > m.rowsVisible;
	if(!scrollable)
	{
		reset();
		return false;
	}

	const TouchGesture & tg = controller->touch();
	const int travel = m.trackHeight - m.thumbHeight;
	const float lastRow = (float)(m.rowsTotal - m.rowsVisible);
	int newFirst = m.firstRow;

	if(tg.began)
	{
		use = Use::None;
		held = false;
		swiping = false;

		const bool onTrack = travel > 0 &&
			tg.startX >= m.trackLeft - THUMB_TOUCH_REACH && tg.startX < m.trackRight &&
			tg.startY >= m.trackTop && tg.startY < m.trackTop + m.trackHeight;
		const bool inArea = tg.startX >= m.areaLeft && tg.startX < m.areaRight &&
			tg.startY >= m.areaTop && tg.startY < m.areaBottom;

		if(onTrack)
			use = Use::Thumb;
		else if(inArea)
		{
			use = Use::Swipe;
			if(flinging)
			{
				// a finger put down on a coasting list stops it, and is not a tap
				flinging = false;
				controller->swallowTap();
			}
		}
		if(use != Use::None)
			rowPos = (float)m.firstRow;
	}

	if(use == Use::Thumb && tg.active)
	{
		// the thumb goes under the finger from touch-down
		flinging = false;
		held = true;
		heldPos = GuiScroll::ThumbPos(tg.y, m.trackTop, m.thumbHeight, travel);
		newFirst = GuiScroll::FirstRowForThumb(heldPos, travel, m.rowsTotal, m.rowsVisible);
		if(tg.dragging && !tg.owner)
			controller->claimDrag(this, false, true);
	}
	else if(use == Use::Swipe && tg.active && tg.dragging)
	{
		if(!tg.owner)
			controller->claimDrag(this, false, true);
		if(tg.owner == this)
		{
			if(!swiping)
			{
				swiping = true;
				anchorRow = (float)m.firstRow;
			}
			rowPos = GuiScroll::DragRow(anchorRow, tg.y - tg.dragOriginY, m.rowPitch, m.rowsTotal, m.rowsVisible);
			newFirst = (int)std::floor(rowPos + 0.5f);
		}
	}

	if(tg.ended)
	{
		if(use == Use::Swipe && swiping && tg.owner == this)
		{
			const float v = GuiScroll::RowFlingVelocity(tg.vy, m.rowPitch);
			if(std::fabs(v) >= GuiScroll::ROW_FLING_STOP && rowPos > 0.0f && rowPos < lastRow)
			{
				flinging = true;
				velocity = v;
			}
		}
		use = Use::None;
		held = false;
		swiping = false;
	}
	else if(flinging && use == Use::None)
	{
		// coasting: advance once a frame (touch is on channel 0, which this is)
		if(!GuiScroll::Coast(rowPos, velocity, controller->getDeltaTime(), 0.0f, lastRow, GuiScroll::ROW_FLING_STOP))
			flinging = false;
		newFirst = (int)std::floor(rowPos + 0.5f);
	}

	if(newFirst < 0) newFirst = 0;
	if(newFirst > m.rowsTotal - m.rowsVisible) newFirst = m.rowsTotal - m.rowsVisible;
	firstRow = newFirst;
	return newFirst != m.firstRow;
}
