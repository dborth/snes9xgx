/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * GuiScrollTouch.h
 *
 * Touch scrolling for a list of rows with a scrollbar: the one place it is
 * done, used by the game list, the settings list and the saves grid.
 *
 *  - A drag in the list scrolls it: the rows follow the finger by whole rows,
 *    and letting go in motion sets it coasting to a stop.
 *  - A finger on the scrollbar holds its thumb, which goes under the finger,
 *    from the moment of touch-down (a thumb is a handle, not something that
 *    waits for a drag to begin).
 *  - A finger put down on a coasting list stops it, and is not a tap.
 *
 * The widget keeps its rows and its scrollbar; it tells this where they are
 * (GuiScrollMetrics) each frame and is told the first row to show.
 * Touch belongs to controller channel 0, so only that controller is looked at.
 ***************************************************************************/
#pragma once

#include "../drivers/InputController.h"

//!Where a list and its scrollbar are on screen, and where it is scrolled to. Rows and pixels are the widget's own.
struct GuiScrollMetrics
{
	int rowsTotal = 0;		//!< rows in the list (rows of cards, for a grid)
	int rowsVisible = 0;	//!< rows shown at once
	int firstRow = 0;		//!< the row at the top now
	float rowPitch = 1.0f;	//!< pixels from one row to the next

	int areaLeft = 0, areaTop = 0, areaRight = 0, areaBottom = 0;	//!< where a drag scrolls the rows

	int trackLeft = 0, trackRight = 0;	//!< the scrollbar's column: a finger anywhere in it (up and down the track) holds the thumb
	int trackTop = 0, trackHeight = 0;	//!< the track itself, without its arrow buttons
	int thumbHeight = 0;				//!< the thumb's height in pixels
};

class GuiScrollTouch
{
	public:
		//!Call every frame, from the widget's update(). \\param firstRow receives the first row to show
		//!\\return true if that differs from metrics.firstRow
		bool update(InputController * controller, const GuiScrollMetrics & metrics, int & firstRow);

		//!A finger holds the thumb; thumbPos() is where it goes, in pixels from the top of the track
		bool thumbHeld() const { return held; }
		int thumbPos() const { return heldPos; }

		//!Stops everything (the list changed, or went away)
		void reset();

	private:
		enum class Use { None, Swipe, Thumb };

		Use use = Use::None;		//!< what the touch in progress began as
		bool held = false;
		int heldPos = 0;
		bool swiping = false;		//!< the drag is ours and moves the rows
		float anchorRow = 0.0f;		//!< the first row when the drag began
		float rowPos = 0.0f;		//!< the first row as a position that can be between rows
		bool flinging = false;
		float velocity = 0.0f;		//!< rows per second
};
