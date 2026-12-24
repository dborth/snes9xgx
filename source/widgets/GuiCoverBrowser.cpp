/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * GuiCoverBrowser.cpp
 ***************************************************************************/

#include "GuiCoverBrowser.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../filebrowser.h"
#include "../coverflow/CoverMemory.h"
#include "../coverflow/CoverFlowLayout.h"
#include "../coverflow/CoverFlowArt.h"
#include "../drivers/Platform.h"

// Layout, in design pixels, inside the card (the card's strip and bar are as in the list)
#define FLOW_COVER_TOP		10		// strip to the top of the tallest cover
#define FLOW_TITLE_TOP		172		// strip to the title under the reflections
#define FLOW_REFLECT_H		44		// how far down a reflection reaches
#define FLOW_REFLECT_ALPHA	96		// of 255, where it starts
#define FLOW_TRACK_ABOVE_BAR 22		// scrollbar track: this far above the bar
#define FLOW_TRACK_MARGIN	80		// and this far in from each side
#define FLOW_TRACK_H		6
#define FLOW_THUMB_W		40
#define FLOW_THUMB_H		10
#define FLOW_PREFETCH		6		// covers kept ready either side of the selection
#define GRID_MIN_GAP		9		// columns: as many as fit with at least this between them
#define GRID_ROWS			2
#define GRID_CELL_W			104
#define GRID_CELL_H			76
#define GRID_LABEL_GAP		8		// picture box to its name: the selection frame (HIGHLIGHT_PAD) and a little air
#define GRID_LABEL_H		24
#define GRID_ROW_GAP		8
#define GRID_TOP			10		// strip to the first row
#define GRID_MARGIN_L		12		// card's left edge to the first column
#define GRID_MARGIN_R		30		// last column to the card's right edge: the scroll bar sits in this gutter,
									// clear of the selected cell's highlight
#define GRID_BAR_W			6
#define GRID_BAR_RIGHT		16		// the scroll bar's distance from the card's right edge
#define GRID_PREFETCH		(gridCols * GRID_ROWS)
#define TOUCH_TRACK_ABOVE	28		// a finger takes hold of the scroll bar from this far above it,
#define TOUCH_TRACK_BELOW	10		// and this far below it
#define TRACK_GRAB			14		// how far from a scroll bar a press still takes hold of it
#define THUMB_HOVER_X		8		// how far beside / above the thumb the pointer still lights it
#define THUMB_HOVER_Y		6
#define HIGHLIGHT_PAD		4
#define CACHE_STOP_TIMEOUT_MS 1000
#define RETRY_SECONDS		0.3f	// how often covers still missing on screen are asked for again
#define FLOW_MAX_DRAWN		16		// most covers a flow draws at once (FLOW_VISIBLE either side is 9)

// The entries first..last, farthest from position first, so each cover overlaps the ones behind it and the
// selected one is drawn last, on top. \return how many were put in order (at most capacity)
static int FarthestFirst(int first, int last, float position, int * order, int capacity)
{
	int count = 0;
	for(int i = first; i <= last && count < capacity; i++)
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
	return count;
}

GuiCoverBrowser::GuiCoverBrowser(int w, int h, int stripHIn, int barHIn, GuiImageData * defaultCoverImage, GuiImageData * starIcon)
	: stripH(stripHIn), barH(barHIn), chrome(this, w, h, stripHIn, barHIn, VIEW_SWITCH_INSET), defaultCover(defaultCoverImage), iconStar(starIcon)
{
	width = w;
	gridCols = (w - GRID_MARGIN_L - GRID_MARGIN_R + GRID_MIN_GAP) / (GRID_CELL_W + GRID_MIN_GAP);
	gridCols = std::max(2, std::min(gridCols, GRID_LABELS / GRID_ROWS)); // one label per cell
	height = h;
	selectable = true;
	focus = 0;

	const GuiTheme & theme = GuiTheme::current();

	trigPrimary.setPrimaryTrigger();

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

	// over the reflections: from clear at the floor to the card's color, so they fade out
	PixelColor clear = theme.surface;
	clear.a = 0;
	reflectionFade = new GuiShape(w - 2, FLOW_REFLECT_H + 6);
	reflectionFade->setParent(this);
	reflectionFade->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	reflectionFade->setPaint(GuiPaint().gradient(clear, theme.surface, 90.0f));

	trackShape = new GuiShape(w - 2 * FLOW_TRACK_MARGIN, FLOW_TRACK_H);
	trackShape->setParent(this);
	trackShape->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	trackShape->setCapsule();
	trackShape->setPaint(GuiPaint().color(theme.outline));
	thumbShape = new GuiShape(FLOW_THUMB_W, FLOW_THUMB_H);
	thumbShape->setParent(this);
	thumbShape->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	thumbShape->setCapsule();
	thumbShape->setStyle(GuiShapeStyle(GuiPaint().color(theme.outlineStrong))
		.onFocus(GuiPaint().color(theme.accent)).onPress(GuiPaint().color(theme.accentDark)));

	const int gridBarH = GRID_ROWS * (GRID_CELL_H + GRID_LABEL_H + GRID_ROW_GAP) - GRID_ROW_GAP;
	gridTrack = new GuiShape(GRID_BAR_W, gridBarH);
	gridTrack->setParent(this);
	gridTrack->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	gridTrack->setCapsule();
	gridTrack->setPaint(GuiPaint().color(theme.outline));
	gridThumbHeight = 24;
	gridThumb = new GuiShape(GRID_BAR_W, gridThumbHeight);
	gridThumb->setParent(this);
	gridThumb->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	gridThumb->setCapsule();
	gridThumb->setStyle(GuiShapeStyle(GuiPaint().color(theme.outlineStrong))
		.onFocus(GuiPaint().color(theme.accent)).onPress(GuiPaint().color(theme.accentDark)));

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

	delete highlight;
	delete reflectionFade;
	delete trackShape;
	delete thumbShape;
	delete gridTrack;
	delete gridThumb;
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
	freeArt();

	if(!cache)
		return;

	// A read stuck in storage cannot be waited for: leak the cache, as the list's preview cache does
	if(!cache->tryShutdown(CACHE_STOP_TIMEOUT_MS))
		(void)cache.release();
	cache.reset();
}

// The folder and Up pictures are plain textures (they need alpha, so they stay out of the RGB565 pool):
// two of 128x92, 94 KiB together, only while a cover view is up
void GuiCoverBrowser::createArt()
{
	if(folderTexture || !renderer)
		return;

	const int w = CoverFlowArt::WIDTH, h = CoverFlowArt::HEIGHT;
	std::vector<uint8_t> pixels((size_t)w * h * 4);

	folderTexture = renderer->createTexture(w, h);
	if(folderTexture)
	{
		CoverFlowArt::RenderFolder(pixels.data(), w, h);
		renderer->loadTextureData(folderTexture, pixels.data(), w, h);
	}

	upTexture = renderer->createTexture(w, h);
	if(upTexture)
	{
		CoverFlowArt::RenderUpArrow(pixels.data(), w, h);
		renderer->loadTextureData(upTexture, pixels.data(), w, h);
	}
}

void GuiCoverBrowser::freeArt()
{
	if(renderer)
	{
		if(folderTexture)
			renderer->destroyTexture(folderTexture);
		if(upTexture)
			renderer->destroyTexture(upTexture);
	}
	folderTexture = nullptr;
	upTexture = nullptr;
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
	gridScroll.reset();
	motion = FlowMotion::Settle;
	touchInside = touchOnTrack = touchTrackHeld = false;
	renderer = platform && platform->getVideo() ? platform->getVideo()->getImageRenderer() : nullptr;
	createArt();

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
	motion = FlowMotion::Settle;
	touchInside = touchOnTrack = touchTrackHeld = false;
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
	topRow = 0;
	dragging = false;
	motion = FlowMotion::Settle;
	touchInside = touchOnTrack = touchTrackHeld = false;
	gridScroll.reset();
}

void GuiCoverBrowser::setContext(const char * text, int positionIn, int total)
{
	chrome.setContext(text, positionIn, total);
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

// A request made while the cache was busy (scrolling fast fills its queue) is dropped, and nothing asks
// again once the selection stops moving. So every so often, ask again for what is on screen and has
// neither loaded nor failed.
void GuiCoverBrowser::requestMissing()
{
	if(!cache || !resolver)
		return;

	const int n = browser.numEntries;
	const int selected = browser.selIndex;
	if(n <= 0 || selected < 0 || selected >= n)
		return;

	int lo, hi;
	if(layout == CoverLayout::Flow)
	{
		lo = selected - 4;
		hi = selected + 4;
	}
	else
	{
		lo = topRow * gridCols;
		hi = lo + gridCols * GRID_ROWS - 1;
	}
	if(lo < 0) lo = 0;
	if(hi > n - 1) hi = n - 1;

	char path[GUI_IMAGE_CACHE_MAX_PATH];
	const int reach = std::max(selected - lo, hi - selected);
	for(int d = 0; d <= reach; d++)
	{
		for(int side = -1; side <= 1; side += 2)
		{
			if(d == 0 && side == 1)
				continue;
			const int i = selected + side * d;
			if(i < lo || i > hi || browserList[i].isdir || cache->isResolved(i))
				continue;
			if(!resolver(resolverContext, i, path, sizeof(path)))
				continue;
			if(i == selected)
				cache->request(i, path);
			else
				cache->prefetch(i, path);
		}
	}
}

void GuiCoverBrowser::addHitRect(float left, float top, float right, float bottom, int index)
{
	if(hitCount >= MAX_HITS)
		return;
	hits[hitCount].x = (int)left;
	hits[hitCount].y = (int)top;
	hits[hitCount].w = (int)(right - left);
	hits[hitCount].h = (int)(bottom - top);
	hits[hitCount].index = index;
	hitCount++;
}

void GuiCoverBrowser::addHit(float centerX, float centerY, int w, int h, int index)
{
	addHitRect(getLeft() + centerX - w / 2.0f, getTop() + centerY - h / 2.0f, getLeft() + centerX + w / 2.0f, getTop() + centerY + h / 2.0f, index);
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

// Where a swipe on the flow may begin: the covers and the scroll bar, not the strip of tabs above or the bar below
bool GuiCoverBrowser::inSwipeArea(float x, float y)
{
	return x >= getLeft() && x < getLeft() + width &&
		y >= getTop() + stripH && y < getTop() + height - barH;
}

// The scroll bar's reach for a finger: wider and taller than for a pointer
bool GuiCoverBrowser::onTouchTrack(float x, float y) const
{
	return trackVisible && x >= trackX - TRACK_GRAB && x < trackX + trackWidth + TRACK_GRAB &&
		y >= trackY - TOUCH_TRACK_ABOVE && y < trackY + FLOW_TRACK_H + TOUCH_TRACK_BELOW;
}

// A finger on the flow. A drag along the row moves it with the finger and lets it fly on letting go; a drag that
// begins on the scroll bar moves the thumb. Both claim the drag, so nothing else under the finger reacts. A tap is
// left to the click handling below (it arrives there as a click on release).
void GuiCoverBrowser::updateFlowTouch(InputController * controller)
{
	const TouchGesture & tg = controller->touch();
	const int n = browser.numEntries;

	if(tg.began)
	{
		touchInside = inSwipeArea(tg.startX, tg.startY);
		touchOnTrack = touchInside && onTouchTrack(tg.startX, tg.startY);
		// a finger put down on a flying row stops it, and is not a click
		if(touchInside && motion == FlowMotion::Fling)
		{
			motion = FlowMotion::Settle;
			controller->swallowTap();
		}
	}
	if(!touchInside)
		return;

	const bool mine = tg.owner == this;

	if(tg.active && tg.dragging && !tg.owner && n > 1)
		controller->claimDrag(this, true, touchOnTrack);

	if(tg.active && tg.dragging && tg.owner == this)
	{
		if(touchOnTrack)
		{
			touchTrackHeld = true;
			select(CoverFlowLayout::TrackIndex((int)tg.x, trackX, trackWidth, n));
		}
		else
		{
			if(motion != FlowMotion::Drag)
			{
				motion = FlowMotion::Drag;
				dragAnchor = position;
			}
			position = CoverFlowLayout::DragPosition(dragAnchor, tg.x - tg.dragOriginX, n);
			select(CoverFlowLayout::NearestIndex(position, n));
		}
	}

	if(tg.ended)
	{
		if(mine && !touchOnTrack)
		{
			const float v = CoverFlowLayout::FlingVelocity(tg.vx);
			const float last = (float)(n - 1);
			// let go past an end (or too slowly to fly): it glides to the selection
			if(std::fabs(v) >= CoverFlowLayout::FLOW_FLING_STOP && position > 0.0f && position < last)
			{
				motion = FlowMotion::Fling;
				flingVelocity = v;
			}
			else
				motion = FlowMotion::Settle;
		}
		else if(tg.tapped && touchOnTrack && n > 1)
		{
			// a tap on the scroll bar goes there
			select(CoverFlowLayout::TrackIndex((int)tg.x, trackX, trackWidth, n));
			pulseTap(controller);
		}
		touchTrackHeld = false;
		touchInside = false;
	}
}

// A finger on the grid: a vertical drag scrolls its rows (a whole row at a time, and letting go in motion sets them
// coasting), and a finger on the scroll bar holds the thumb. The selection stays on a cell that is on screen.
void GuiCoverBrowser::updateGridTouch(InputController * controller)
{
	const int n = browser.numEntries;
	const int rowsTotal = (n + gridCols - 1) / gridCols;

	if(!trackVisible)
	{
		gridScroll.reset();
		touchTrackHeld = false;
		return;
	}

	GuiScrollMetrics m;
	m.rowsTotal = rowsTotal;
	m.rowsVisible = GRID_ROWS;
	m.firstRow = topRow;
	m.rowPitch = GRID_CELL_H + GRID_LABEL_H + GRID_ROW_GAP;
	m.areaLeft = getLeft();
	m.areaTop = getTop() + stripH;
	m.areaRight = getLeft() + width - GRID_MARGIN_R;
	m.areaBottom = getTop() + height - barH;
	m.trackLeft = trackX;
	m.trackRight = getLeft() + width;
	m.trackTop = trackY;
	m.trackHeight = trackHeight;
	m.thumbHeight = gridThumbHeight;

	int first;
	if(gridScroll.update(controller, m, first))
	{
		topRow = first;
		const int keep = CoverFlowLayout::GridKeepVisible(browser.selIndex, gridCols, first, GRID_ROWS, n);
		if(keep != browser.selIndex)
			select(keep);
	}
	touchTrackHeld = gridScroll.thumbHeld();
}

void GuiCoverBrowser::update(InputController * controller)
{
	if(!controller || state == STATE::DISABLED || !cache)
		return;

	requestAround();
	if(retryDue)
	{
		retryDue = false;
		requestMissing();
	}
	cache->update();

	const int n = browser.numEntries;
	if(n <= 0)
		return;

	const InputPadData & pad = controller->getPadData();
	const int channel = std::min(std::max(controller->getChannel(), 0), CHANNELS - 1);
	const int selected = browser.selIndex;
	const bool grid = layout == CoverLayout::Grid;
	const int hover = pad.validPointer ? hitAt(pad.cursor_x, pad.cursor_y) : -1;

	// Who is driving: the pointer, from when it moves or touches until a direction is pressed. While the
	// pointer drives, only what is under it counts: a click on the tabs or a button is theirs, not ours.
	const bool moved = haveCursor[channel] && (pad.cursor_x != lastCursorX[channel] || pad.cursor_y != lastCursorY[channel]);
	if(pad.validPointer)
	{
		if(moved || pad.isTouch)
			usingPointer[channel] = true;
		lastCursorX[channel] = pad.cursor_x;
		lastCursorY[channel] = pad.cursor_y;
		haveCursor[channel] = true;
	}
	else
	{
		usingPointer[channel] = false;
		haveCursor[channel] = false;
	}

	// A grid follows the pointer, but only when the pointer moves: it must not fight the D-pad
	if(grid && usingPointer[channel] && moved && hover >= 0 && hover != selected)
		select(hover);

	if(focus == 1)
	{
		int dx = 0, dy = 0;
		if(controller->left()) dx = -1;
		else if(controller->right()) dx = 1;
		else if(controller->up()) dy = -1;
		else if(controller->down()) dy = 1;

		if(dx || dy)
		{
			usingPointer[channel] = false;
			const int target = CoverFlowLayout::NextSelection(grid, gridCols, selected, n, dx, dy);
			if(target != selected)
				select(target);
		}
	}

	// Dragging a scroll bar: press on it, then the selection follows the pointer while the button is held
	bool onTrack = false;
	if(trackVisible && pad.validPointer && n > 1)
	{
		if(trigPrimary.isHeld(controller))
		{
			const int w = grid ? GRID_BAR_W : trackWidth, h = grid ? trackHeight : FLOW_TRACK_H;
			if(!dragging && pad.cursor_x >= trackX - TRACK_GRAB && pad.cursor_x < trackX + w + TRACK_GRAB &&
			   pad.cursor_y >= trackY - TRACK_GRAB && pad.cursor_y < trackY + h + TRACK_GRAB)
				dragging = true;
			if(dragging)
			{
				if(grid)
				{
					const int rowsTotal = (n + gridCols - 1) / gridCols;
					const int row = CoverFlowLayout::GridRowFromTrack(pad.cursor_y, trackY, trackHeight, rowsTotal);
					select(CoverFlowLayout::GridIndexForRow(row, browser.selIndex, gridCols, n));
				}
				else
					select(CoverFlowLayout::TrackIndex(pad.cursor_x, trackX, trackWidth, n));
				onTrack = true;
			}
		}
		else
			dragging = false;
	}
	else
		dragging = false;

	// the pointer on the thumb (a little beside it too: it is a thin target) lights it, as in the list
	thumbHover = trackVisible && pad.validPointer && n > 1 &&
		pad.cursor_x >= thumbLeft - THUMB_HOVER_X && pad.cursor_x < thumbLeft + thumbW + THUMB_HOVER_X &&
		pad.cursor_y >= thumbTop - THUMB_HOVER_Y && pad.cursor_y < thumbTop + thumbH + THUMB_HOVER_Y;

	if(grid)
		updateGridTouch(controller);
	else
		updateFlowTouch(controller);

	if(!onTrack && trigPrimary.isClicked(controller))
	{
		if(pad.validPointer && usingPointer[channel])
		{
			// the pointer drives: only a cover under it counts
			if(hover >= 0 && hover != browser.selIndex)
			{
				select(hover);
				if(grid)
					activated = true;	// grid cells do not move: one click opens
				pulseTap(controller);
			}
			else if(hover >= 0)
			{
				activated = true;
				pulseTap(controller);
			}
		}
		else if(focus == 1)
			activated = true;
	}
}

// What an entry is drawn with and how big it is in a boxW x boxH box: its cover (or the default one
// while it has none), or the folder / Up picture
bool GuiCoverBrowser::pictureFor(int index, float boxW, float boxH, Picture & p)
{
	const BROWSERENTRY & e = browserList[index];
	float fit;

	p.image = nullptr;
	if(e.isdir)
	{
		p.texture = isUpEntry(index) ? upTexture : folderTexture;
		p.textureWidth = CoverFlowArt::WIDTH;
		p.textureHeight = CoverFlowArt::HEIGHT;
		if(!p.texture)
			return false;
		fit = std::min(boxW / p.textureWidth, boxH / p.textureHeight);
	}
	else
	{
		GuiImageData * img = cache ? cache->get(index) : nullptr;
		if(img && !img->getTexture())
			img = nullptr;
		const bool isDefault = !img;
		if(isDefault)
			img = defaultCover;

		p.image = img;
		p.texture = img->getTexture();
		p.textureWidth = img->getWidth();
		p.textureHeight = img->getHeight();
		if(!p.texture || p.textureWidth < 1 || p.textureHeight < 1)
			return false;
		fit = std::min(boxW / p.textureWidth, boxH / p.textureHeight);
		if(!isDefault && fit > 1.0f)
			fit = 1.0f;	// a cover is never blown up
	}

	p.width = p.textureWidth * fit;
	p.height = p.textureHeight * fit;
	return true;
}

// A grid cell: the entry's picture fitted in a boxW x boxH box around (centerX, centerY), framed when selected
void GuiCoverBrowser::drawEntry(int index, float centerX, float centerY, int boxW, int boxH, bool selected)
{
	const BROWSERENTRY & e = browserList[index];
	const float relX = centerX - width / 2.0f;	// offsets from the card's middle, which is where
	const float relY = centerY - height / 2.0f;	// the CENTRE/MIDDLE aligned parts count from

	Picture p;
	if(!pictureFor(index, (float)boxW, (float)boxH, p))
		return;

	if(selected)
	{
		highlight->setSize((int)p.width + 2 * HIGHLIGHT_PAD, (int)p.height + 2 * HIGHLIGHT_PAD);
		highlight->setPosition((int)relX, (int)relY);
		highlight->setAlpha(255);
		highlight->draw();
	}

	if(e.isdir)
	{
		// the picture's own size, scaled about its middle
		renderer->drawTexture(p.texture, getLeft() + centerX - p.textureWidth / 2.0f, getTop() + centerY - p.textureHeight / 2.0f,
			(uint16_t)p.textureWidth, (uint16_t)p.textureHeight, 0.0f,
			p.width / p.textureWidth, p.height / p.textureHeight, 255);
	}
	else
	{
		coverImage.setImage(p.image);
		coverImage.setPosition((int)relX, (int)relY);
		coverImage.setScaleX(p.width / p.textureWidth);
		coverImage.setScaleY(p.height / p.textureHeight);
		coverImage.setAlpha(255);
		coverImage.draw();

		if(e.favorite)
		{
			starImage.setImage(iconStar);
			starImage.setPosition((int)(relX + p.width / 2 - 12), (int)(relY - p.height / 2 + 12));
			starImage.setScale(1.0f);
			starImage.setAlpha(255);
			starImage.draw();
		}
	}

	addHit(centerX, centerY, (int)p.width, (int)p.height, index);
}

// The flow's scroll bar: where the row is in the list. The thumb is gray, blue while the pointer is
// on it and while it is held, like the list's.
void GuiCoverBrowser::drawFlowTrack(int n)
{
	const float fraction = n > 1 ? std::min(1.0f, std::max(0.0f, position / (float)(n - 1))) : 0.0f;
	const int trackW = width - 2 * FLOW_TRACK_MARGIN;
	const int trackLocalY = height - barH - FLOW_TRACK_ABOVE_BAR;
	const int thumbLocalX = FLOW_TRACK_MARGIN + (int)(fraction * (trackW - FLOW_THUMB_W));
	const int thumbLocalY = trackLocalY + (FLOW_TRACK_H - FLOW_THUMB_H) / 2;
	trackShape->setPosition(FLOW_TRACK_MARGIN, trackLocalY);
	trackShape->draw();
	thumbShape->setPosition(thumbLocalX, thumbLocalY);
	thumbShape->setState(dragging || touchTrackHeld ? STATE::HELD : thumbHover ? STATE::SELECTED : STATE::DEFAULT);
	thumbShape->draw();
	trackX = getLeft() + FLOW_TRACK_MARGIN;
	trackY = getTop() + trackLocalY;
	trackWidth = trackW;
	trackVisible = n > 1;
	thumbLeft = getLeft() + thumbLocalX;
	thumbTop = getTop() + thumbLocalY;
	thumbW = FLOW_THUMB_W;
	thumbH = FLOW_THUMB_H;
}

// One cover of the 3D flow: cut into strips, each a quad with its corners projected and its own part of
// the texture; or its reflection, the same strips below the floor upside down. offset is how far the
// cover is from the middle of the row, bounds receives the cover's extent on screen (left, top, right, bottom).
void GuiCoverBrowser::drawCover3D(int index, float offset, float centerX, float floorY, bool reflection, float * bounds)
{
	const float boxW = COVERFLOW_COVER_W, boxH = COVERFLOW_COVER_H;
	Picture p;
	if(!pictureFor(index, boxW, boxH, p))
		return;

	const CoverFlowLayout::Pose pose = CoverFlowLayout::FlowPose(offset);
	const int strips = CoverFlowLayout::FlowStrips(offset);
	const float reflectH = std::min(p.height, (float)FLOW_REFLECT_H);
	const float shown = reflectH / p.height;	// the lowest part of the cover that the reflection shows

	for(int j = 0; j < strips; j++)
	{
		const float u0 = (float)j / strips, u1 = (float)(j + 1) / strips;
		CoverFlowLayout::Quad q;
		float uvs[8];
		int alpha = pose.alpha;

		if(!reflection)
		{
			q = CoverFlowLayout::FlowStrip(pose, u0, u1, p.width, p.height, boxH, centerX, floorY);
			const float v[8] = { u0, 0.0f,  u1, 0.0f,  u1, 1.0f,  u0, 1.0f };
			memcpy(uvs, v, sizeof(uvs));
		}
		else
		{
			q = CoverFlowLayout::FlowReflection(pose, u0, u1, p.width, reflectH, boxH, centerX, floorY);
			const float v[8] = { u0, 1.0f,  u1, 1.0f,  u1, 1.0f - shown,  u0, 1.0f - shown };
			memcpy(uvs, v, sizeof(uvs));
			alpha = pose.alpha * FLOW_REFLECT_ALPHA / 255;
		}

		float corners[8];
		for(int c = 0; c < 4; c++)
		{
			corners[c * 2] = q.p[c].x;
			corners[c * 2 + 1] = q.p[c].y;
			if(bounds)
			{
				bounds[0] = std::min(bounds[0], q.p[c].x);
				bounds[1] = std::min(bounds[1], q.p[c].y);
				bounds[2] = std::max(bounds[2], q.p[c].x);
				bounds[3] = std::max(bounds[3], q.p[c].y);
			}
		}
		renderer->drawTextureQuad(p.texture, (uint16_t)p.textureWidth, (uint16_t)p.textureHeight, corners, uvs, (uint8_t)alpha);
	}
}

void GuiCoverBrowser::drawFlow(float seconds)
{
	const int n = browser.numEntries;
	if(motion == FlowMotion::Fling)
	{
		// the selection follows the row as it flies, so the title and the covers being fetched do too
		if(!CoverFlowLayout::FlingStep(position, flingVelocity, seconds, n))
			motion = FlowMotion::Settle;
		select(CoverFlowLayout::NearestIndex(position, n));
	}
	else if(motion == FlowMotion::Settle)
		position = CoverFlowLayout::EaseToward(position, (float)browser.selIndex, seconds);
	// (while a finger drags, update() sets the position)

	const float centerX = getLeft() + width / 2.0f;
	const float floorLocal = (float)(stripH + FLOW_COVER_TOP + COVERFLOW_COVER_H);
	const float floorY = getTop() + floorLocal;

	int first = (int)std::floor(position - CoverFlowLayout::FLOW_VISIBLE);
	int last = (int)std::ceil(position + CoverFlowLayout::FLOW_VISIBLE);
	if(first < 0) first = 0;
	if(last > n - 1) last = n - 1;

	int order[FLOW_MAX_DRAWN];
	const int count = FarthestFirst(first, last, position, order, FLOW_MAX_DRAWN);

	// the reflections, faded out by the card's color laid over them, then the covers
	for(int k = 0; k < count; k++)
		drawCover3D(order[k], order[k] - position, centerX, floorY, true, nullptr);
	reflectionFade->setPosition(1, (int)floorLocal);
	reflectionFade->draw();

	const int nearest = (int)std::lround(position);
	hitCount = 0;
	for(int k = 0; k < count; k++)
	{
		const int i = order[k];
		const float offset = i - position;

		if(i == nearest && std::fabs(offset) < 0.55f)
		{
			// the frame behind the selected cover, around the cover as it stands on screen
			Picture p;
			if(pictureFor(i, COVERFLOW_COVER_W, COVERFLOW_COVER_H, p))
			{
				const CoverFlowLayout::Quad q = CoverFlowLayout::FlowStrip(CoverFlowLayout::FlowPose(offset), 0.0f, 1.0f, p.width, p.height, COVERFLOW_COVER_H, centerX, floorY);
				const float left = std::min(q.p[0].x, q.p[3].x), right = std::max(q.p[1].x, q.p[2].x);
				const float top = std::min(q.p[0].y, q.p[1].y), bottom = std::max(q.p[2].y, q.p[3].y);
				highlight->setSize((int)(right - left) + 2 * HIGHLIGHT_PAD, (int)(bottom - top) + 2 * HIGHLIGHT_PAD);
				highlight->setPosition((int)((left + right) / 2 - (getLeft() + width / 2.0f)), (int)((top + bottom) / 2 - (getTop() + height / 2.0f)));
				highlight->setAlpha(255);
				highlight->draw();
			}
		}

		float bounds[4] = { 1e9f, 1e9f, -1e9f, -1e9f };
		drawCover3D(i, offset, centerX, floorY, false, bounds);
		if(bounds[2] > bounds[0])
			addHitRect(bounds[0], bounds[1], bounds[2], bounds[3], i);

		const BROWSERENTRY & e = browserList[i];
		if(e.favorite && !e.isdir && std::fabs(offset) < 0.55f)
		{
			// the star, on the selected cover's top right corner
			starImage.setImage(iconStar);
			starImage.setPosition((int)(bounds[2] - 14 - (getLeft() + width / 2.0f)), (int)(bounds[1] + 14 - (getTop() + height / 2.0f)));
			starImage.setScale(1.0f);
			starImage.setAlpha(255);
			starImage.draw();
		}
	}

	setTitle(title, titleIndex, browser.selIndex);
	title->setPosition(0, stripH + FLOW_TITLE_TOP);
	title->draw();

	drawFlowTrack(n);
}

void GuiCoverBrowser::drawGrid()
{
	const int n = browser.numEntries;
	topRow = CoverFlowLayout::GridTopRow(browser.selIndex, gridCols, GRID_ROWS, n, topRow);

	const int gapX = (width - GRID_MARGIN_L - GRID_MARGIN_R - gridCols * GRID_CELL_W) / (gridCols - 1);
	hitCount = 0;
	for(int slot = 0; slot < gridCols * GRID_ROWS; slot++)
	{
		const int c = slot % gridCols, r = slot / gridCols;
		const int i = (topRow + r) * gridCols + c;

		GuiText * label = gridLabel[slot];
		if(i >= n)
		{
			gridLabelIndex[slot] = -1;
			continue;
		}

		const float left = GRID_MARGIN_L + c * (GRID_CELL_W + gapX);
		const float top = stripH + GRID_TOP + r * (GRID_CELL_H + GRID_LABEL_H + GRID_ROW_GAP);
		drawEntry(i, left + GRID_CELL_W / 2.0f, top + GRID_CELL_H / 2.0f, GRID_CELL_W, GRID_CELL_H, i == browser.selIndex);

		setTitle(label, gridLabelIndex[slot], i);
		label->setPosition((int)(left + GRID_CELL_W / 2.0f - width / 2.0f), (int)(top + GRID_CELL_H + GRID_LABEL_GAP));
		const bool isSelected = i == browser.selIndex;
		if(gridLabelSelected[slot] != isSelected)
		{
			gridLabelSelected[slot] = isSelected;
			label->setColor(isSelected ? GuiTheme::current().text : GuiTheme::current().textMuted);
		}
		label->setScroll(isSelected ? SCROLL::HORIZONTAL : SCROLL::NONE);
		label->draw();
	}

	// a scroll bar when the entries do not all fit
	const int rowsTotal = (n + gridCols - 1) / gridCols;
	trackVisible = rowsTotal > GRID_ROWS;
	if(trackVisible)
	{
		const int barLocalX = width - GRID_BAR_RIGHT;
		const int barLocalY = stripH + GRID_TOP;
		const int barHeight = GRID_ROWS * (GRID_CELL_H + GRID_LABEL_H + GRID_ROW_GAP) - GRID_ROW_GAP;

		int thumbHeight = barHeight * GRID_ROWS / rowsTotal;
		if(thumbHeight < 24) thumbHeight = 24;
		if(thumbHeight != gridThumbHeight)
		{
			gridThumbHeight = thumbHeight;
			gridThumb->setSize(GRID_BAR_W, thumbHeight);
		}
		// held by a finger, the thumb is under it; otherwise it sits at the row
		const int thumbY = gridScroll.thumbHeld() ? barLocalY + gridScroll.thumbPos() :
			barLocalY + (barHeight - thumbHeight) * topRow / (rowsTotal - GRID_ROWS);

		gridTrack->setPosition(barLocalX, barLocalY);
		gridTrack->draw();
		gridThumb->setPosition(barLocalX, thumbY);
		gridThumb->setState(dragging || touchTrackHeld ? STATE::HELD : thumbHover ? STATE::SELECTED : STATE::DEFAULT);
		gridThumb->draw();

		trackX = getLeft() + barLocalX;
		trackY = getTop() + barLocalY;
		trackHeight = barHeight;
		thumbLeft = getLeft() + barLocalX;
		thumbTop = getTop() + thumbY;
		thumbW = GRID_BAR_W;
		thumbH = thumbHeight;
	}
}

void GuiCoverBrowser::draw()
{
	if(!this->isVisible())
		return;

	chrome.draw();

	if(cache && browser.numEntries > 0 && browserList)
	{
		const float seconds = platform->getVideo()->getDeltaTime();
		retryClock += seconds;
		if(retryClock >= RETRY_SECONDS)
		{
			retryClock = 0.0f;
			retryDue = true;
		}

		if(layout == CoverLayout::Flow)
			drawFlow(seconds);
		else
			drawGrid();
	}

	this->updateEffects();
}
