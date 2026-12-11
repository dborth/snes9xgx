/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * GuiViewSwitch.cpp
 ***************************************************************************/

#include "GuiViewSwitch.h"

#if COVERFLOW_ENABLED

static const PixelColor ICON_LIT = { 255, 255, 255, 255 };

GuiViewSwitch::GuiViewSwitch()
{
	width = VIEW_SWITCH_W;
	height = VIEW_SWITCH_H;
	selectable = false;
	trig.setPrimaryTrigger();

	const GuiTheme & theme = GuiTheme::current();

	back = new GuiShape(VIEW_SWITCH_W, VIEW_SWITCH_H);
	back->setParent(this);
	back->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	back->setCapsule();
	back->setPaint(GuiPaint().color(theme.outline));

	lit = new GuiShape(SEGMENT_W, VIEW_SWITCH_H - 4);
	lit->setParent(this);
	lit->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	lit->setCapsule();
	lit->setPaint(GuiPaint().color(theme.accent));

	// list: 3 bars; cover flow: a tall cover with a shorter one each side; grid: 4 squares
	static const int w[ICON_SHAPES] = { 12, 12, 12,  6, 3, 3,  4, 4, 4, 4 };
	static const int h[ICON_SHAPES] = {  2,  2,  2, 10, 7, 7,  4, 4, 4, 4 };
	for(int i = 0; i < ICON_SHAPES; i++)
	{
		icon[i] = new GuiShape(w[i], h[i]);
		icon[i]->setParent(this);
		icon[i]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	}
	iconBox(0, 0, 0, -4, 12, 2);
	iconBox(1, 0, 0, 0, 12, 2);
	iconBox(2, 0, 0, 4, 12, 2);
	iconBox(3, 1, 0, 0, 6, 10);
	// 2 px between each side cover and the middle one: the 3 px wide boxes sit 1 px off a whole centre
	iconBox(4, 1, -7, 0, 3, 7);
	iconBox(5, 1, 6, 0, 3, 7);
	iconBox(6, 2, -3, -3, 4, 4);
	iconBox(7, 2, 3, -3, 4, 4);
	iconBox(8, 2, -3, 3, 4, 4);
	iconBox(9, 2, 3, 3, 4, 4);

	paintIcons();
	setActive(GameBrowserView::List);
}

GuiViewSwitch::~GuiViewSwitch()
{
	delete back;
	delete lit;
	for(int i = 0; i < ICON_SHAPES; i++)
		delete icon[i];
}

// places an icon shape: its middle at (dx, dy) from the middle of the segment
void GuiViewSwitch::iconBox(int shape, int segment, int dx, int dy, int w, int h)
{
	const int cx = 2 + segment * PITCH + SEGMENT_W / 2;
	const int cy = VIEW_SWITCH_H / 2;
	icon[shape]->setPosition(cx + dx - w / 2, cy + dy - h / 2);
}

void GuiViewSwitch::paintIcons()
{
	const GuiTheme & theme = GuiTheme::current();
	for(int i = 0; i < ICON_SHAPES; i++)
	{
		const int segment = i < 3 ? 0 : (i < 6 ? 1 : 2);
		const bool isLit = segment == (int)active;
		icon[i]->setPaint(GuiPaint().color(isLit ? ICON_LIT : theme.textMuted));
	}
}

void GuiViewSwitch::setActive(GameBrowserView view)
{
	active = view;
	lit->setPosition(2 + (int)view * PITCH, 2);
	paintIcons();
}

bool GuiViewSwitch::takeRequest(GameBrowserView & view)
{
	if(!hasRequest)
		return false;
	hasRequest = false;
	view = requested;
	return true;
}

void GuiViewSwitch::update(InputController * controller)
{
	if(!controller || state == STATE::DISABLED)
		return;

	const InputPadData & pad = controller->getPadData();
	if(!pad.validPointer || !trig.isClicked(controller))
		return;

	const int x = pad.cursor_x - this->getLeft();
	const int y = pad.cursor_y - this->getTop();
	if(x < 0 || x >= VIEW_SWITCH_W || y < -3 || y >= VIEW_SWITCH_H + 3) // a little slack: it is a small target
		return;

	int segment = (x - 2) / PITCH;
	if(segment < 0) segment = 0;
	if(segment >= SEGMENTS) segment = SEGMENTS - 1;
	if(segment != (int)active)
	{
		requested = (GameBrowserView)segment;
		hasRequest = true;
	}
}

void GuiViewSwitch::draw()
{
	if(!this->isVisible())
		return;

	back->draw();
	lit->draw();
	for(int i = 0; i < ICON_SHAPES; i++)
		icon[i]->draw();

	this->updateEffects();
}

#endif // COVERFLOW_ENABLED
