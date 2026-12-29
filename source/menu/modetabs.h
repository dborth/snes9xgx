/****************************************************************************
 * Snes9x GX
 * Daryl Borth 2026
 * modetabs.h
 *
 * The mode tabs of the game list: Browse | Favorites | Recent, on a recessed track in the header,
 * with a glyph at each end for the buttons that step through them (L and R on a pad; see listcontrols.h for
 * what each controller shows, and setGlyphs()). The open tab is a white pill; a pointer (or touch) can click any tab.
 ***************************************************************************/
#pragma once

#include "libgui/Gui.h"
#include "listcontrols.h"

#define MODE_TAB_COUNT 3
#define MODE_TABS_H		38	// the height of the whole bar

class GuiModeTabs : public GuiElement
{
	public:
		//!\param names The label of each tab
		GuiModeTabs(const char * const names[MODE_TAB_COUNT]);
		~GuiModeTabs();

		//!Opens this tab (it is only shown as open; the game list is switched by the caller)
		void setMode(int mode);

		//!The tab clicked by a pointer or touch since the last call, or -1
		int takeClickedTab();

		//!Shows the buttons of the controller in use at the ends of the track: previous mode on the left, next on the right.
		//!A button the controller does not have is left out; the slots keep their width, so the tabs do not move.
		void setGlyphs(const ListGlyph & prev, const ListGlyph & next);

		void draw() override;
		void update(InputController * controller) override;

	private:
		GuiShape * track;
		GuiGlyph * glyphL;
		GuiGlyph * glyphR;
		GuiTrigger * trigClick;
		GuiShape * tabShape[MODE_TAB_COUNT];
		GuiText * tabText[MODE_TAB_COUNT];
		GuiText * tabTextOpen[MODE_TAB_COUNT];
		GuiButton * tabBtn[MODE_TAB_COUNT];
		int activeMode;
		int clickedTab;
		int glyphSlotW;

		void applyLook();
		void placeGlyph(GuiGlyph * glyph, const ListGlyph & wanted, int slotX);
};
