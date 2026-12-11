/****************************************************************************
 * Snes9x GX
 * Daryl Borth 2026
 * modetabs.cpp
 ***************************************************************************/

#include "modetabs.h"
#include "menustyle.h"

#define TRACK_H			38		// the recessed track
#define TRACK_PAD		4		// track edge to the tabs
#define TAB_H			30
#define TAB_PAD_X		14		// tab edge to its label
#define TAB_GAP			2
#define GLYPH_MARGIN	8		// L / R glyph to the first / last tab
#define TAB_FONT		19
#define TAB_TEXT_Y		2		// a font's line box carries room for descenders: the labels sit this far low to look centred

GuiModeTabs::GuiModeTabs(const char * const names[MODE_TAB_COUNT]) : activeMode(0), clickedTab(-1)
{
	const MenuPalette& p = MenuPaletteCurrent();

	trigClick = new GuiTrigger;
	trigClick->setPrimaryTrigger();

	glyphL = new GuiGlyph(GLYPH::BUMPER, "L");
	glyphR = new GuiGlyph(GLYPH::BUMPER, "R");

	int tabW[MODE_TAB_COUNT];
	int tabsW = 0;
	for(int i = 0; i < MODE_TAB_COUNT; i++)
	{
		tabText[i] = new GuiText(names[i], TAB_FONT, MenuRGBA(255, 255, 255, 215));
		tabTextOpen[i] = new GuiText(names[i], TAB_FONT, p.text);
		tabText[i]->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
		tabTextOpen[i]->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
		tabText[i]->setPosition(0, TAB_TEXT_Y);
		tabTextOpen[i]->setPosition(0, TAB_TEXT_Y);

		tabW[i] = tabText[i]->getTextWidth() + 2 * TAB_PAD_X;
		tabsW += tabW[i] + (i > 0 ? TAB_GAP : 0);
	}

	const int glyphW = glyphL->getWidth();
	const int glyphH = glyphL->getHeight();
	glyphSlotW = glyphW; // the bumper: the widest glyph a controller shows here
	glyphSlotH = glyphH;
	width = TRACK_PAD + glyphW + GLYPH_MARGIN + tabsW + GLYPH_MARGIN + glyphW + TRACK_PAD;
	height = TRACK_H;

	track = new GuiShape(width, height);
	track->setParent(this);
	track->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	track->setPosition(0, 0);
	track->setCapsule();
	track->setPaint(MenuTrackPaint());

	glyphL->setParent(this);
	glyphL->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	glyphL->setPosition(TRACK_PAD, (TRACK_H - glyphH) / 2);

	glyphR->setParent(this);
	glyphR->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	glyphR->setPosition(width - TRACK_PAD - glyphW, (TRACK_H - glyphH) / 2);

	// until the first setGlyphs(): nothing, rather than an L and R the controller may not have
	glyphL->setVisible(false);
	glyphR->setVisible(false);

	int x = TRACK_PAD + glyphW + GLYPH_MARGIN;
	for(int i = 0; i < MODE_TAB_COUNT; i++)
	{
		tabShape[i] = new GuiShape(tabW[i], TAB_H);
		tabShape[i]->setCapsule();
		tabShape[i]->setTransition(0.08f);

		tabBtn[i] = new GuiButton(tabW[i], TAB_H);
		tabBtn[i]->setParent(this);
		tabBtn[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
		tabBtn[i]->setPosition(x, (TRACK_H - TAB_H) / 2);
		tabBtn[i]->setImage(tabShape[i]);
		tabBtn[i]->setTrigger(trigClick);
		tabBtn[i]->setSelectable(false); // the D-pad leaves them alone; L and R are for that
		tabBtn[i]->setSoundOver(nullptr);
		tabBtn[i]->setSoundClick(nullptr);

		x += tabW[i] + TAB_GAP;
	}

	applyLook();
}

GuiModeTabs::~GuiModeTabs()
{
	for(int i = 0; i < MODE_TAB_COUNT; i++)
	{
		delete tabBtn[i];
		delete tabShape[i];
		delete tabText[i];
		delete tabTextOpen[i];
	}
	delete glyphL;
	delete glyphR;
	delete track;
	delete trigClick;
}

// The open tab is a white pill with dark text; the others are bare text that lights up under the pointer
void GuiModeTabs::applyLook()
{
	for(int i = 0; i < MODE_TAB_COUNT; i++)
	{
		const bool open = (i == activeMode);
		tabShape[i]->setStyle(open ? GuiShapeStyle(MenuTabActivePaint()).onFocus(MenuTabActivePaint())
		                           : GuiShapeStyle(MenuTabRestPaint()).onFocus(MenuTabHoverPaint()));
		tabBtn[i]->setLabel(open ? tabTextOpen[i] : tabText[i]);
	}
}

void GuiModeTabs::setMode(int mode)
{
	if(mode < 0 || mode >= MODE_TAB_COUNT || mode == activeMode)
		return;

	activeMode = mode;
	applyLook();
}

// Puts a glyph in the middle of its end slot of the track, or hides it
void GuiModeTabs::placeGlyph(GuiGlyph * glyph, const ListGlyph & wanted, int slotX)
{
	if(!wanted.exists())
	{
		glyph->setVisible(false);
		return;
	}

	glyph->set(wanted.glyphKind(), wanted.letter);
	glyph->setPosition(slotX + (glyphSlotW - glyph->getWidth()) / 2, (TRACK_H - glyph->getHeight()) / 2);
	glyph->setVisible(true);
}

void GuiModeTabs::setGlyphs(const ListGlyph & prev, const ListGlyph & next)
{
	placeGlyph(glyphL, prev, TRACK_PAD);
	placeGlyph(glyphR, next, width - TRACK_PAD - glyphSlotW);
}

int GuiModeTabs::takeClickedTab()
{
	const int tab = clickedTab;
	clickedTab = -1;
	return tab;
}

void GuiModeTabs::update(InputController * controller)
{
	if(state == STATE::DISABLED || !controller)
		return;

	for(int i = 0; i < MODE_TAB_COUNT; i++)
	{
		tabBtn[i]->update(controller);

		if(tabBtn[i]->getState() == STATE::CLICKED)
		{
			tabBtn[i]->resetState();
			if(i != activeMode)
				clickedTab = i;
		}
	}
}

void GuiModeTabs::draw()
{
	if(!this->isVisible())
		return;

	track->draw();
	glyphL->draw();
	glyphR->draw();

	for(int i = 0; i < MODE_TAB_COUNT; i++)
		tabBtn[i]->draw();

	this->updateEffects();
}
