/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * GuiCardChrome.cpp
 ***************************************************************************/

#include "GuiCardChrome.h"

namespace
{
	const int STRIP_FONT = 15;
	const int STRIP_MARGIN = 13;	// text to the strip's ends
	const int STRIP_SPACE = 5;		// between the position and "of 13"
	const int STRIP_TEXT_Y = 2;		// text sits this far below the strip's middle: a font's line box centres capitals high
	const int STRIP_TEXT_RESERVE = 70;	// room kept at the right end for the position
}

GuiCardChrome::GuiCardChrome(GuiElement * owner, int w, int h, int stripH, int barH, int stripInset) : inset(stripInset)
{
	const GuiTheme & theme = GuiTheme::current();

	// the card everything sits on
	card = new GuiShape(w, h);
	card->setParent(owner);
	card->setCorners(GuiCorners(theme.radius));
	card->setStyle(theme.cardStyle());

	// the strip across the top of the card: where the list is, or what it holds
	if(stripH > 0)
	{
		const float r = theme.radius - 1.0f;
		strip = new GuiShape(w - 2, stripH - 1);
		strip->setParent(owner);
		strip->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
		strip->setPosition(1, 1);
		strip->setCorners(GuiCorners(r, r, 0.0f, 0.0f));
		strip->setPaint(GuiPaint().color(theme.surface));

		stripLine = new GuiShape(w - 2, 1);
		stripLine->setParent(owner);
		stripLine->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
		stripLine->setPosition(1, stripH);
		stripLine->setPaint(GuiPaint().color(theme.outline));

		stripText = new GuiText(nullptr, STRIP_FONT, theme.textMuted);
		stripText->setParent(strip);
		stripText->setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
		stripText->setPosition(STRIP_MARGIN, STRIP_TEXT_Y);
		stripText->setMaxWidth(w - 2 * STRIP_MARGIN - STRIP_TEXT_RESERVE - inset);

		stripPos = new GuiText(nullptr, STRIP_FONT - 2, theme.textMuted);
		stripPos->setParent(strip);
		stripPos->setAlignment(ALIGN_H::RIGHT, ALIGN_V::MIDDLE);
		stripPos->setPosition(-STRIP_MARGIN - inset, STRIP_TEXT_Y);

		stripIndex = new GuiText(nullptr, STRIP_FONT - 2, theme.textMuted);
		stripIndex->setParent(strip);
		stripIndex->setAlignment(ALIGN_H::RIGHT, ALIGN_V::MIDDLE);
		stripIndex->setPosition(-STRIP_MARGIN - inset, STRIP_TEXT_Y);
	}

	// the bar across the bottom: the same gray as the strip, with the card's bottom corners
	if(barH > 0)
	{
		const float r = theme.radius - 1.0f;
		bar = new GuiShape(w - 2, barH - 2);
		bar->setParent(owner);
		bar->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
		bar->setPosition(1, h - barH + 1);
		bar->setCorners(GuiCorners(0.0f, 0.0f, r, r));
		bar->setPaint(GuiPaint().color(theme.surface));

		barLine = new GuiShape(w - 2, 1);
		barLine->setParent(owner);
		barLine->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
		barLine->setPosition(1, h - barH);
		barLine->setPaint(GuiPaint().color(theme.outline));
	}
}

GuiCardChrome::~GuiCardChrome()
{
	delete stripText;
	delete stripPos;
	delete stripIndex;
	delete strip;
	delete stripLine;
	delete bar;
	delete barLine;
	delete card;
}

void GuiCardChrome::setContext(const char * text, int position, int total)
{
	if(!stripText)
		return;

	stripText->setRawText(text ? text : "");

	stripHasPos = position > 0 && total > 0;
	if(stripHasPos)
	{
		char s[24];
		stripPos->setRawText(TrFormat("of %d", total).c_str()); // (the position, "9", is its own text before it)
		snprintf(s, sizeof(s), "%d", position);
		stripIndex->setRawText(s);
		stripIndex->setPosition(-(STRIP_MARGIN + inset + stripPos->getTextWidth() + STRIP_SPACE), STRIP_TEXT_Y);
	}
}

void GuiCardChrome::draw()
{
	card->draw();

	if(strip)
	{
		strip->draw();
		stripLine->draw();
		stripText->draw();
		if(stripHasPos)
		{
			stripPos->draw();
			stripIndex->draw();
		}
	}

	if(bar)
	{
		bar->draw();
		barLine->draw();
	}
}
