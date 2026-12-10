/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * GuiCoverBrowser.cpp
 ***************************************************************************/

#include "GuiCoverBrowser.h"

#if COVERFLOW_ENABLED

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../filebrowser.h"
#include "../coverflow/CoverMemory.h"
#include "../coverflow/CoverFlowLayout.h"
#include "../drivers/Platform.h"

// Layout, in design pixels, inside the card (the card's strip and bar are as in the list)
#define FLOW_COVER_TOP		16		// strip to the top of the selected cover
#define FLOW_TITLE_TOP		160		// strip to the title under it
#define FLOW_TRACK_ABOVE_BAR 22		// scrollbar track: this far above the bar
#define FLOW_TRACK_MARGIN	80		// and this far in from each side
#define FLOW_TRACK_H		6
#define FLOW_THUMB_W		40
#define FLOW_THUMB_H		10
#define TRACK_GRAB			14		// how far from the track a press still takes hold of it
#define FLOW_PREFETCH		6		// covers kept ready either side of the selection
#define GRID_COLS			5
#define GRID_ROWS			2
#define GRID_CELL_W			104
#define GRID_CELL_H			76
#define GRID_LABEL_H		20
#define GRID_ROW_GAP		8
#define GRID_TOP			10		// strip to the first row
#define GRID_MARGIN			20
#define GRID_PREFETCH		(GRID_COLS * GRID_ROWS)
#define HIGHLIGHT_PAD		4
#define STRIP_FONT			15
#define STRIP_SPACE			5
#define TEXT_Y				2
#define CACHE_STOP_TIMEOUT_MS 1000

static const PixelColor FOLDER_COLOR = { 229, 185, 74, 255 };

GuiCoverBrowser::GuiCoverBrowser(int w, int h, int stripHIn, int barHIn, GuiImageData * defaultCoverImage, GuiImageData * starIcon)
	: stripH(stripHIn), barH(barHIn), defaultCover(defaultCoverImage), iconStar(starIcon)
{
	width = w;
	height = h;
	selectable = true;
	focus = 0;

	const GuiTheme & theme = GuiTheme::current();

	trigPrimary.setPrimaryTrigger();

	cardShape = new GuiShape(w, h);
	cardShape->setParent(this);
	cardShape->setCorners(GuiCorners(theme.radius));
	cardShape->setStyle(theme.cardStyle());

	if(stripH > 0)
	{
		const float r = theme.radius - 1.0f;
		stripShape = new GuiShape(w - 2, stripH - 1);
		stripShape->setParent(this);
		stripShape->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
		stripShape->setPosition(1, 1);
		stripShape->setCorners(GuiCorners(r, r, 0.0f, 0.0f));
		stripShape->setPaint(GuiPaint().color(theme.surface));

		stripLine = new GuiShape(w - 2, 1);
		stripLine->setParent(this);
		stripLine->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
		stripLine->setPosition(1, stripH);
		stripLine->setPaint(GuiPaint().color(theme.outline));

		stripText = new GuiText(nullptr, STRIP_FONT, theme.textMuted);
		stripText->setParent(stripShape);
		stripText->setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
		stripText->setPosition(13, TEXT_Y);
		stripText->setMaxWidth(w - 26 - 70);

		stripPos = new GuiText(nullptr, STRIP_FONT - 2, theme.textMuted);
		stripPos->setParent(stripShape);
		stripPos->setAlignment(ALIGN_H::RIGHT, ALIGN_V::MIDDLE);
		stripPos->setPosition(-13, TEXT_Y);

		stripIndex = new GuiText(nullptr, STRIP_FONT - 2, theme.textMuted);
		stripIndex->setParent(stripShape);
		stripIndex->setAlignment(ALIGN_H::RIGHT, ALIGN_V::MIDDLE);
		stripIndex->setPosition(-13, TEXT_Y);
	}

	if(barH > 0)
	{
		const float r = theme.radius - 1.0f;
		barShape = new GuiShape(w - 2, barH - 2);
		barShape->setParent(this);
		barShape->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
		barShape->setPosition(1, h - barH + 1);
		barShape->setCorners(GuiCorners(0.0f, 0.0f, r, r));
		barShape->setPaint(GuiPaint().color(theme.surface));

		barLine = new GuiShape(w - 2, 1);
		barLine->setParent(this);
		barLine->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
		barLine->setPosition(1, h - barH);
		barLine->setPaint(GuiPaint().color(theme.outline));
	}

	coverImage.setParent(this);
	coverImage.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	starImage.setParent(this);
	starImage.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);

	// the frame around the selected entry
	highlight = new GuiShape(16, 16);
	highlight->setParent(this);
	highlight->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	highlight->setCorners(GuiCorners(6.0f));
	highlight->setPaint(GuiPaint().color(theme.accent));

	// a folder: a body and its tab
	tile = new GuiShape(16, 16);
	tile->setParent(this);
	tile->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	tile->setCorners(GuiCorners(6.0f));
	tile->setPaint(GuiPaint().color(FOLDER_COLOR));
	tileTab = new GuiShape(16, 8);
	tileTab->setParent(this);
	tileTab->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	tileTab->setCorners(GuiCorners(4.0f, 4.0f, 0.0f, 0.0f));
	tileTab->setPaint(GuiPaint().color(FOLDER_COLOR));

	// the Up One Level tile
	plate = new GuiShape(16, 16);
	plate->setParent(this);
	plate->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	plate->setCorners(GuiCorners(8.0f));
	plate->setPaint(GuiPaint().color(theme.textMuted));
	arrowHead = new GuiShape(16, 16);
	arrowHead->setParent(this);
	arrowHead->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	arrowHead->setShape(SHAPE::TRIANGLE_UP);
	arrowHead->setPaint(GuiPaint().color(theme.surface));
	arrowShaft = new GuiShape(16, 16);
	arrowShaft->setParent(this);
	arrowShaft->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	arrowShaft->setPaint(GuiPaint().color(theme.surface));

	trackShape = new GuiShape(w - 2 * FLOW_TRACK_MARGIN, FLOW_TRACK_H);
	trackShape->setParent(this);
	trackShape->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	trackShape->setCapsule();
	trackShape->setPaint(GuiPaint().color(theme.outline));
	thumbShape = new GuiShape(FLOW_THUMB_W, FLOW_THUMB_H);
	thumbShape->setParent(this);
	thumbShape->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	thumbShape->setCapsule();
	thumbShape->setPaint(GuiPaint().color(theme.outlineStrong));

	title = new GuiText(nullptr, 20, theme.text);
	title->setParent(this);
	title->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
	title->setMaxWidth(w - 60);

	for(int i = 0; i < GRID_LABELS; i++)
	{
		gridLabel[i] = new GuiText(nullptr, 13, theme.textMuted);
		gridLabel[i]->setParent(this);
		gridLabel[i]->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
		gridLabel[i]->setMaxWidth(GRID_CELL_W + 8);
		gridLabelIndex[i] = -1;
		gridLabelSelected[i] = false;
	}
}

GuiCoverBrowser::~GuiCoverBrowser()
{
	stop();

	delete stripText;
	delete stripPos;
	delete stripIndex;
	delete stripShape;
	delete stripLine;
	delete barShape;
	delete barLine;
	delete cardShape;
	delete highlight;
	delete tile;
	delete tileTab;
	delete plate;
	delete arrowHead;
	delete arrowShaft;
	delete trackShape;
	delete thumbShape;
	delete title;
	for(int i = 0; i < GRID_LABELS; i++)
		delete gridLabel[i];
}

void GuiCoverBrowser::onMemoryReleased(void * context)
{
	// CoverMemory::Release(): the memory is going away right now, drop every cover first
	static_cast<GuiCoverBrowser *>(context)->releaseCache();
}

void GuiCoverBrowser::releaseCache()
{
	if(!cache)
		return;

	// A read stuck in storage cannot be waited for: leak the cache, as the list's preview cache does
	if(!cache->tryShutdown(CACHE_STOP_TIMEOUT_MS))
		(void)cache.release();
	cache.reset();
}

bool GuiCoverBrowser::start(CoverLayout newLayout, GuiPreviewPathResolver newResolver, void * newResolverContext)
{
	resolver = newResolver;
	resolverContext = newResolverContext;

	if(cache && layout == newLayout)
		return true;

	releaseCache();

	CoverMemory::Plan plan;
	if(!CoverMemory::Acquire(&plan))
		return false;

	layout = newLayout;

	// Covers are decoded to the size they are drawn at: that is what keeps them small
	const int boxW = layout == CoverLayout::Flow ? plan.coverWidth : GRID_CELL_W;
	const int boxH = layout == CoverLayout::Flow ? plan.coverHeight : GRID_CELL_H;
	int radius = layout == CoverLayout::Flow ? FLOW_PREFETCH : GRID_PREFETCH;
	if(radius * 2 + 1 > plan.cacheCapacity)
		radius = (plan.cacheCapacity - 1) / 2;
	if(radius < 1)
		radius = 1;

	cache.reset(new GuiImageAsyncCache(plan.cacheCapacity, radius, boxW, boxH));
	cache->setTexturePool(plan.pool);

	if(!listeningForRelease)
		listeningForRelease = CoverMemory::AddReleaseListener(&GuiCoverBrowser::onMemoryReleased, this);

	flush();
	position = (float)browser.selIndex;
	return true;
}

void GuiCoverBrowser::stop()
{
	releaseCache();
	if(listeningForRelease)
	{
		CoverMemory::RemoveReleaseListener(&GuiCoverBrowser::onMemoryReleased, this);
		listeningForRelease = false;
	}
	// Give the memory back as soon as no cover view needs it (a game starting would do it anyway)
	CoverMemory::Release();
}

void GuiCoverBrowser::flush()
{
	if(cache)
		cache->flush();
	requestedIndex = -1;
	titleIndex = -1;
	for(int i = 0; i < GRID_LABELS; i++)
		gridLabelIndex[i] = -1;
	hitCount = 0;
	dragging = false;
	topRow = 0;
}

void GuiCoverBrowser::setContext(const char * text, int positionIn, int total)
{
	if(!stripText)
		return;

	stripText->setRawText(text ? text : "");

	stripHasPos = positionIn > 0 && total > 0;
	if(stripHasPos)
	{
		char s[24];
		snprintf(s, sizeof(s), "of %d", total);
		stripPos->setRawText(s);
		snprintf(s, sizeof(s), "%d", positionIn);
		stripIndex->setRawText(s);
		stripIndex->setPosition(-(13 + stripPos->getTextWidth() + STRIP_SPACE), TEXT_Y);
	}
}

void GuiCoverBrowser::select(int index)
{
	if(browser.numEntries <= 0)
		return;
	if(index < 0) index = 0;
	if(index > browser.numEntries - 1) index = browser.numEntries - 1;
	if(index == browser.selIndex)
		return;

	// the list's page window follows the selection, so going back to the list shows it
	browser.selIndex = index;
	if(index < browser.pageIndex)
		browser.pageIndex = index;
	else if(index >= browser.pageIndex + FILE_PAGESIZE)
		browser.pageIndex = index - FILE_PAGESIZE + 1;
	if(browser.pageIndex < 0)
		browser.pageIndex = 0;
	selectionChanged = true;
}

void GuiCoverBrowser::requestAround()
{
	if(!cache || !resolver)
		return;

	const int selected = browser.selIndex;
	if(selected == requestedIndex)
		return;
	requestedIndex = selected;

	const int n = browser.numEntries;
	if(selected < 0 || selected >= n)
		return;

	char path[GUI_IMAGE_CACHE_MAX_PATH];
	if(!browserList[selected].isdir && resolver(resolverContext, selected, path, sizeof(path)))
		cache->request(selected, path);

	// nearest first: the cache drops prefetches that do not fit its queue
	const int radius = cache->getPrefetchRadius();
	for(int d = 1; d <= radius; d++)
	{
		for(int side = -1; side <= 1; side += 2)
		{
			const int i = selected + side * d;
			if(i < 0 || i >= n || browserList[i].isdir)
				continue;
			if(resolver(resolverContext, i, path, sizeof(path)))
				cache->prefetch(i, path);
		}
	}
}

void GuiCoverBrowser::addHit(float centerX, float centerY, int w, int h, int index)
{
	if(hitCount >= MAX_HITS)
		return;
	hits[hitCount].x = getLeft() + (int)(centerX - w / 2.0f);
	hits[hitCount].y = getTop() + (int)(centerY - h / 2.0f);
	hits[hitCount].w = w;
	hits[hitCount].h = h;
	hits[hitCount].index = index;
	hitCount++;
}

int GuiCoverBrowser::hitAt(int x, int y) const
{
	// the last drawn is the nearest, so look from the back
	for(int i = hitCount - 1; i >= 0; i--)
	{
		const Hit & hit = hits[i];
		if(x >= hit.x && x < hit.x + hit.w && y >= hit.y && y < hit.y + hit.h)
			return hit.index;
	}
	return -1;
}

bool GuiCoverBrowser::isUpEntry(int index)
{
	// fileop.cpp adds it first in every folder, as "..": "Up One Level"
	return index >= 0 && index < browser.numEntries && browserList[index].isdir && strcmp(browserList[index].filename, "..") == 0;
}

void GuiCoverBrowser::setTitle(GuiText * text, int & shownIndex, int index)
{
	if(shownIndex == index)
		return;
	shownIndex = index;
	text->setRawText(index >= 0 && index < browser.numEntries ? browserList[index].displayname : "");
}

void GuiCoverBrowser::update(InputController * controller)
{
	if(!controller || state == STATE::DISABLED || !cache)
		return;

	requestAround();
	cache->update();

	const int n = browser.numEntries;
	if(n <= 0)
		return;

	const InputPadData & pad = controller->getPadData();
	const int selected = browser.selIndex;
	const bool grid = layout == CoverLayout::Grid;
	const int hover = pad.validPointer ? hitAt(pad.cursor_x, pad.cursor_y) : -1;

	// A grid follows the pointer, but only when the pointer moves: it must not fight the D-pad
	if(grid && hover >= 0 && hover != selected && (pad.cursor_x != lastCursorX || pad.cursor_y != lastCursorY))
		select(hover);
	lastCursorX = pad.cursor_x;
	lastCursorY = pad.cursor_y;

	if(focus == 1)
	{
		int dx = 0, dy = 0;
		if(controller->left()) dx = -1;
		else if(controller->right()) dx = 1;
		else if(controller->up()) dy = -1;
		else if(controller->down()) dy = 1;

		const int target = CoverFlowLayout::NextSelection(grid, GRID_COLS, selected, n, dx, dy);
		if(target != selected)
			select(target);
	}

	// Dragging along the track: press on it, then the row follows the pointer while the button is held
	bool onTrack = false;
	if(!grid && n > 1 && pad.validPointer)
	{
		if(trigPrimary.isHeld(controller))
		{
			if(!dragging && pad.cursor_x >= trackX - TRACK_GRAB && pad.cursor_x < trackX + trackWidth + TRACK_GRAB &&
			   pad.cursor_y >= trackY - TRACK_GRAB && pad.cursor_y < trackY + FLOW_TRACK_H + TRACK_GRAB)
				dragging = true;
			if(dragging)
			{
				select(CoverFlowLayout::TrackIndex(pad.cursor_x, trackX, trackWidth, n));
				onTrack = true;
			}
		}
		else
			dragging = false;
	}
	else
		dragging = false;

	if(!onTrack && trigPrimary.isClicked(controller))
	{
		if(hover >= 0 && hover != browser.selIndex)
		{
			select(hover);
			if(grid)
				activated = true;	// grid cells do not move: one click opens
		}
		else if(hover >= 0 || (focus == 1 && !pad.isTouch)) // a touch on nothing does nothing
			activated = true;
	}
}

void GuiCoverBrowser::drawEntry(int index, float centerX, float centerY, int boxW, int boxH, float scaleX, float scaleY, int alpha, bool selected)
{
	const BROWSERENTRY & e = browserList[index];
	const float relX = centerX - width / 2.0f;	// offsets from the card's middle, which is where
	const float relY = centerY - height / 2.0f;	// the CENTRE/MIDDLE aligned parts count from

	GuiImageData * img = nullptr;
	float fit = 1.0f;
	float drawW, drawH;

	if(e.isdir)
	{
		drawW = boxW * scaleX;
		drawH = boxH * scaleY;
	}
	else
	{
		img = cache ? cache->get(index) : nullptr;
		if(img && !img->getTexture())
			img = nullptr;
		if(!img)
			img = defaultCover;

		const int iw = img->getWidth(), ih = img->getHeight();
		if(iw < 1 || ih < 1)
			return;
		fit = std::min(boxW / (float)iw, boxH / (float)ih);
		if(img != defaultCover && fit > 1.0f)
			fit = 1.0f;	// a cover is never blown up
		drawW = iw * fit * scaleX;
		drawH = ih * fit * scaleY;
	}

	if(selected)
	{
		highlight->setSize((int)drawW + 2 * HIGHLIGHT_PAD, (int)drawH + 2 * HIGHLIGHT_PAD);
		highlight->setPosition((int)relX, (int)relY);
		highlight->setAlpha(alpha);
		highlight->draw();
	}

	if(isUpEntry(index))
	{
		// Up One Level: a plate with an arrow on it
		const int pw = (int)(drawW * 0.64f), ph = (int)(drawH * 0.8f);
		plate->setSize(pw, ph);
		plate->setPosition((int)relX, (int)relY);
		plate->setAlpha(alpha);
		plate->draw();

		const CoverFlowLayout::UpArrowShape g = CoverFlowLayout::UpArrow(pw, ph);
		const int top = (int)relY - g.height() / 2;
		arrowHead->setSize(g.headWidth, g.headHeight);
		arrowHead->setPosition((int)relX, top + g.headHeight / 2);
		arrowHead->setAlpha(alpha);
		arrowHead->draw();
		arrowShaft->setSize(g.shaftWidth, g.shaftHeight);
		arrowShaft->setPosition((int)relX, top + g.headHeight + g.shaftHeight / 2);
		arrowShaft->setAlpha(alpha);
		arrowShaft->draw();
	}
	else if(e.isdir)
	{
		// a folder: body below, tab on its top left
		const int bodyW = (int)(drawW * 0.62f), bodyH = (int)(drawH * 0.52f);
		const int tabW = bodyW * 42 / 100, tabH = std::max(4, (int)(drawH * 0.10f));
		tile->setSize(bodyW, bodyH);
		tile->setPosition((int)relX, (int)(relY + tabH / 2));
		tile->setAlpha(alpha);
		tileTab->setSize(tabW, tabH);
		tileTab->setPosition((int)(relX - bodyW / 2 + tabW / 2), (int)(relY + tabH / 2 - bodyH / 2 - tabH / 2));
		tileTab->setAlpha(alpha);
		tileTab->draw();
		tile->draw();
	}
	else
	{
		coverImage.setImage(img);
		coverImage.setPosition((int)relX, (int)relY);
		coverImage.setScaleX(fit * scaleX);
		coverImage.setScaleY(fit * scaleY);
		coverImage.setAlpha(alpha);
		coverImage.draw();

		if(e.favorite)
		{
			const float s = std::min(1.0f, scaleX);
			starImage.setImage(iconStar);
			starImage.setPosition((int)(relX + drawW / 2 - 12 * s), (int)(relY - drawH / 2 + 12 * s));
			starImage.setScale(s);
			starImage.setAlpha(alpha);
			starImage.draw();
		}
	}

	addHit(centerX, centerY, (int)drawW, (int)drawH, index);
}

void GuiCoverBrowser::drawFlow(float seconds)
{
	const int n = browser.numEntries;
	position = CoverFlowLayout::EaseToward(position, (float)browser.selIndex, seconds);

	const float centerX = width / 2.0f;
	const float centerY = stripH + FLOW_COVER_TOP + COVERFLOW_COVER_H / 2.0f;

	int first = (int)std::floor(position - CoverFlowLayout::FLOW_VISIBLE);
	int last = (int)std::ceil(position + CoverFlowLayout::FLOW_VISIBLE);
	if(first < 0) first = 0;
	if(last > n - 1) last = n - 1;

	// farthest first, so each cover overlaps the ones behind it and the selected one is on top
	int order[16];
	int count = 0;
	for(int i = first; i <= last && count < 16; i++)
		order[count++] = i;
	for(int a = 1; a < count; a++)
	{
		const int v = order[a];
		int b = a - 1;
		while(b >= 0 && std::fabs(order[b] - position) < std::fabs(v - position))
		{
			order[b + 1] = order[b];
			b--;
		}
		order[b + 1] = v;
	}

	const int nearest = (int)std::lround(position);
	hitCount = 0;
	for(int k = 0; k < count; k++)
	{
		const int i = order[k];
		const CoverFlowLayout::Slot s = CoverFlowLayout::FlowSlot(i - position);
		drawEntry(i, centerX + s.x, centerY, COVERFLOW_COVER_W, COVERFLOW_COVER_H, s.scaleX, s.scaleY, s.alpha, i == nearest);
	}

	setTitle(title, titleIndex, browser.selIndex);
	title->setPosition(0, stripH + FLOW_TITLE_TOP);
	title->draw();

	// where the row is in the list
	const float fraction = n > 1 ? std::min(1.0f, std::max(0.0f, position / (float)(n - 1))) : 0.0f;
	const int trackW = width - 2 * FLOW_TRACK_MARGIN;
	const int trackY = height - barH - FLOW_TRACK_ABOVE_BAR;
	trackShape->setPosition(FLOW_TRACK_MARGIN, trackY);
	trackX = getLeft() + FLOW_TRACK_MARGIN;
	this->trackY = getTop() + trackY;
	this->trackWidth = trackW;
	trackShape->draw();
	thumbShape->setPosition(FLOW_TRACK_MARGIN + (int)(fraction * (trackW - FLOW_THUMB_W)), trackY + (FLOW_TRACK_H - FLOW_THUMB_H) / 2);
	thumbShape->draw();
}

void GuiCoverBrowser::drawGrid()
{
	const int n = browser.numEntries;
	topRow = CoverFlowLayout::GridTopRow(browser.selIndex, GRID_COLS, GRID_ROWS, n, topRow);

	const int gapX = (width - 2 * GRID_MARGIN - GRID_COLS * GRID_CELL_W) / (GRID_COLS - 1);
	hitCount = 0;
	for(int slot = 0; slot < GRID_COLS * GRID_ROWS; slot++)
	{
		const int c = slot % GRID_COLS, r = slot / GRID_COLS;
		const int i = (topRow + r) * GRID_COLS + c;

		GuiText * label = gridLabel[slot];
		if(i >= n)
		{
			gridLabelIndex[slot] = -1;
			continue;
		}

		const float left = GRID_MARGIN + c * (GRID_CELL_W + gapX);
		const float top = stripH + GRID_TOP + r * (GRID_CELL_H + GRID_LABEL_H + GRID_ROW_GAP);
		drawEntry(i, left + GRID_CELL_W / 2.0f, top + GRID_CELL_H / 2.0f, GRID_CELL_W, GRID_CELL_H, 1.0f, 1.0f, 255, i == browser.selIndex);

		setTitle(label, gridLabelIndex[slot], i);
		label->setPosition((int)(left + GRID_CELL_W / 2.0f - width / 2.0f), (int)(top + GRID_CELL_H + 4));
		const bool isSelected = i == browser.selIndex;
		if(gridLabelSelected[slot] != isSelected)
		{
			gridLabelSelected[slot] = isSelected;
			label->setColor(isSelected ? GuiTheme::current().text : GuiTheme::current().textMuted);
		}
		label->setScroll(isSelected ? SCROLL::HORIZONTAL : SCROLL::NONE);
		label->draw();
	}
}

void GuiCoverBrowser::draw()
{
	if(!this->isVisible())
		return;

	cardShape->draw();
	if(stripShape)
	{
		stripShape->draw();
		stripLine->draw();
		stripText->draw();
		if(stripHasPos)
		{
			stripPos->draw();
			stripIndex->draw();
		}
	}
	if(barShape)
	{
		barShape->draw();
		barLine->draw();
	}

	if(cache && browser.numEntries > 0 && browserList)
	{
		if(layout == CoverLayout::Flow)
			drawFlow(platform->getVideo()->getDeltaTime());
		else
			drawGrid();
	}

	this->updateEffects();
}

#endif // COVERFLOW_ENABLED
