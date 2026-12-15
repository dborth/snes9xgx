/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * GuiCardChrome.h
 *
 * The frame of the game list's card, shared by every view of it (rows, Cover
 * Flow, Grid) so they cannot drift apart: the card, a context strip across
 * the top ("where the list is, or what it holds", and where the selection is
 * in it) and a bar across the bottom for the owner's hints. Not an element:
 * the owner holds one, draws it first, and draws its content on top.
 ***************************************************************************/
#pragma once

#include "libgui/Gui.h"

class GuiCardChrome
{
	public:
		//!\param owner The element the card is drawn on (the shapes are positioned inside it)
		//!\param w,h Size of the card
		//!\param stripH Height of the strip across the top (0: none)
		//!\param barH Height of the bar across the bottom (0: none)
		//!\param stripInset Room kept free at the right end of the strip, for something the owner puts there
		GuiCardChrome(GuiElement * owner, int w, int h, int stripH, int barH, int stripInset);
		~GuiCardChrome();
		GuiCardChrome(const GuiCardChrome &) = delete;
		GuiCardChrome & operator=(const GuiCardChrome &) = delete;

		//!Sets the strip's text and, at its right end, where the selection is in the list
		//!\param position The selection's place, 1 to total (0: not shown)
		void setContext(const char * text, int position, int total);

		//!Draws the card, the strip and the bar
		void draw();

	private:
		const int inset;
		GuiShape * card;
		GuiShape * strip = nullptr;
		GuiShape * stripLine = nullptr;
		GuiText * stripText = nullptr;
		GuiText * stripPos = nullptr;	// "of 13", at the right end
		GuiText * stripIndex = nullptr;	// the "2" before it: two texts so "of 13" is drawn the same whatever the
		bool stripHasPos = false;		// number is (glyphs sit on whole pixels, so a digit of another width would shift "of")
		GuiShape * bar = nullptr;
		GuiShape * barLine = nullptr;
};
