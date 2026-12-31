/****************************************************************************
 * libgui
 * Daryl Borth 2026
 * GuiTooltip.cpp
 *
 * See GuiTooltip.h.
 ***************************************************************************/
#include "Gui.h"
#include <algorithm>

static const int kFontSize = 18;
static const int kPadX = 10, kPadY = 6;
static const int kMargin = 4;		// kept clear at the screen's edges
static const int kCorner = 8;		// the tail stays clear of the bubble's corners
static const int kFadeFrames = 8;

// tooltips that came due while the screen was being drawn
static std::vector<GuiTooltip*> pending;

GuiTooltip::GuiTooltip(const char * text) :
	label(text, kFontSize, GuiTheme::current().textInverse),
	side(SIDE::ABOVE), shownSide(SIDE::ABOVE), hasTail(true), showing(false), delay(DEFAULT_DELAY),
	owner(nullptr), since(0), lastFrame(0)
{
	const GuiTheme& theme = GuiTheme::current();
	setColors(GuiShapeStyle(GuiPaint().color(theme.text).shadow(theme.shadowBlur * 0.5f, theme.shadow, 0.0f, 2.0f)),
		theme.text, theme.textInverse);

	bubble.setParent(this);
	tail.setParent(this);
	label.setParent(this);
}

GuiTooltip::~GuiTooltip()
{
	unqueue();
}

void GuiTooltip::unqueue()
{
	pending.erase(std::remove(pending.begin(), pending.end(), this), pending.end());
}

void GuiTooltip::setText(const char * t)
{
	label.setMaxWidth(0);
	label.setText(t);
}

void GuiTooltip::setColors(const GuiShapeStyle& bubbleStyle, PixelColor tailFill, PixelColor ink)
{
	bubble.setStyle(bubbleStyle);
	tailColor = tailFill;
	label.setColor(ink);
}

void GuiTooltip::resetText()
{
	label.setMaxWidth(0);
	label.resetText();
}

GuiTooltip::Position GuiTooltip::place(int ax, int ay, int aw, int ah, int w, int h, int screenW, int screenH, SIDE preferred)
{
	const int above = ay - TAIL_H - h;
	const int below = ay + ah + TAIL_H;
	const bool fitsAbove = above >= kMargin;
	const bool fitsBelow = below + h <= screenH - kMargin;

	Position p;
	p.side = preferred;
	if(preferred == SIDE::ABOVE && !fitsAbove && fitsBelow)
		p.side = SIDE::BELOW;
	else if(preferred == SIDE::BELOW && !fitsBelow && fitsAbove)
		p.side = SIDE::ABOVE;

	const int centre = ax + aw / 2;
	p.x = std::max(kMargin, std::min(centre - w / 2, screenW - kMargin - w));
	p.y = std::max(kMargin, std::min(p.side == SIDE::ABOVE ? above : below, screenH - kMargin - h));
	p.tailX = std::max((int)kCorner, std::min(centre - TAIL_W / 2 - p.x, w - kCorner - TAIL_W));
	return p;
}

void GuiTooltip::track(GuiElement& anchor, bool active)
{
	const uint32_t now = platform->getVideo()->getFrameTimer();
	// whether the owner reported in this frame or the one before (the timer can also be reset)
	const bool fresh = owner && now >= lastFrame && now - lastFrame <= 1;

	if(!active)
	{
		if(owner == &anchor)
		{
			owner = nullptr;
			showing = false;
			unqueue();
		}
		return;
	}

	if(owner != &anchor && fresh)
		return; // another control has it

	if(owner != &anchor || !fresh)
	{
		owner = &anchor;
		since = now;
	}
	lastFrame = now;

	const uint32_t held = now - since;
	showing = held >= (uint32_t)delay && label.getLength() > 0;
	if(!showing)
		return;

	const int screenW = platform->getVideo()->getScreenWidth();
	const int screenH = platform->getVideo()->getScreenHeight();
	const int textW = label.getTextWidth();
	const int w = std::min(textW + 2 * kPadX, screenW - 2 * kMargin);
	const int h = label.getFontSize() + 2 * kPadY;
	if(textW > w - 2 * kPadX)
		label.setMaxWidth(w - 2 * kPadX);

	const Position p = place(anchor.getLeft(), anchor.getTop(), anchor.getWidth(), anchor.getHeight(), w, h, screenW, screenH, side);
	shownSide = p.side;
	setSize(w, h);
	setPosition(p.x, p.y);
	bubble.setSize(w, h);
	bubble.setCorners(GuiCorners((float)kCorner));
	tail.setSize(TAIL_W, TAIL_H);
	tail.setArrow(shownSide == SIDE::ABOVE ? SHAPE::TRIANGLE_DOWN : SHAPE::TRIANGLE_UP, tailColor, tailColor);
	tail.setPosition(p.tailX, shownSide == SIDE::ABOVE ? h - 1 : 1 - TAIL_H);
	setAlpha(std::min(255, (int)((held - delay + 1) * 255 / kFadeFrames)));

	unqueue();
	pending.push_back(this);
}

void GuiTooltip::draw()
{
	if(!isVisible())
		return;

	bubble.draw();
	if(hasTail)
		tail.draw();
	label.draw();
}

void GuiTooltip::drawPending()
{
	for(GuiTooltip * t : pending)
		t->draw();
	pending.clear();
}
