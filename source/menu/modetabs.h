/****************************************************************************
 * Snes9x GX
 * Daryl Borth 2026
 * modetabs.h
 *
 * The mode tabs of the game list: Browse | Favorites | Recent, on a recessed track in the header,
 * with the L and R glyphs at the ends (the buttons that step through them). The open tab is a white
 * pill; a pointer (or touch) can click any tab.
 ***************************************************************************/
#pragma once

#include "libgui/Gui.h"

#define MODE_TAB_COUNT 3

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

		void applyLook();
};
