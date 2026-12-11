/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * GuiViewSwitch.h
 *
 * Three small icons (list, cover flow, grid) in a capsule, the active one lit. Clicking one
 * asks GuiGameBrowser to show that view. Shapes only: no image assets.
 ***************************************************************************/
#pragma once

#include "../coverflow/CoverFlowConfig.h"

#if COVERFLOW_ENABLED

#include "libgui/Gui.h"
#include "GameBrowserView.h"

class GuiViewSwitch : public GuiElement
{
	public:
		GuiViewSwitch();
		~GuiViewSwitch();

		void setActive(GameBrowserView view);
		//!\return true once per click on an icon other than the active one
		bool takeRequest(GameBrowserView & view);

		void draw() override;
		void update(InputController * controller) override;

	private:
		static const int SEGMENTS = 3;
		static const int SEGMENT_W = 26;
		static const int PITCH = 27;
		static const int ICON_SHAPES = 10;

		void paintIcons();
		void iconBox(int shape, int segment, int dx, int dy, int w, int h);

		GuiTrigger trig;
		GuiShape * back;
		GuiShape * lit;
		GuiShape * icon[ICON_SHAPES];
		GameBrowserView active = GameBrowserView::List;
		GameBrowserView requested = GameBrowserView::List;
		bool hasRequest = false;
};

#endif // COVERFLOW_ENABLED
