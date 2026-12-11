/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * GameBrowserView.h
 ***************************************************************************/
#pragma once

//!How the game list is shown. List is always available; the others need the cover memory
//!(see coverflow/CoverMemory.h) and are not compiled at all when COVERFLOW_ENABLED is 0.
//!The values are the BROWSERVIEW_* settings.
enum class GameBrowserView
{
	List,
	CoverFlow,
	Grid
};

// The view switch (three icons) sits at the right end of the card's top strip. The strip's
// "9 of 13" moves left by this much to make room.
#define VIEW_SWITCH_W 84
#define VIEW_SWITCH_H 22
#define VIEW_SWITCH_INSET (VIEW_SWITCH_W + 8)
