/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * GuiCoverBrowser.h
 *
 * The Cover Flow and Grid views of the game list. They show the same list as
 * GuiGameBrowser (the browser / browserList globals), as covers instead of
 * rows, and are owned and driven by it (see GuiGameBrowser::setView()): the
 * menu never talks to this class.
 *
 * Folders and the "Up One Level" entry are tiles in the flow/grid like any
 * other entry. Covers are decoded to the size they are drawn at and live in
 * the memory CoverMemory reserved, so only what is on screen (and a little
 * either side) is ever resident.
 ***************************************************************************/
#pragma once

#include "../coverflow/CoverFlowConfig.h"

#include "libgui/Gui.h"
#include "libgui/GuiImageData.h"
#include "GuiCardChrome.h"
#include "GuiGameBrowser.h"
#include "GameBrowserView.h"
#include "GuiImageAsyncCache.h"

#include <memory>

enum class CoverLayout
{
	Flow,
	Grid
};

class GuiCoverBrowser : public GuiElement
{
	public:
		//!\param w,h Size of the card; stripH, barH as for GuiGameBrowser
		//!\param defaultCoverImage,starIcon Borrowed, not copied (GuiGameBrowser already has them in memory,
		//!and the memory this feature is careful with is the small main heap); they must outlive this object
		GuiCoverBrowser(int w, int h, int stripH, int barH, GuiImageData * defaultCoverImage, GuiImageData * starIcon);
		~GuiCoverBrowser();

		//!Reserves the cover memory (CoverMemory::Acquire()) and starts the cover cache for layout.
		//!Calling it again for the same layout does nothing; for the other layout it restarts the cache.
		//!\return false if the memory is not there: the caller stays with the list
		bool start(CoverLayout layout, GuiPreviewPathResolver resolver, void * resolverContext);
		//!Stops the cache (its memory goes back to CoverMemory, which is released too)
		void stop();
		//!\return true while covers can be shown. Turns false by itself when CoverMemory::Release() takes
		//!the memory away (a game is starting), after which the owner goes back to the list
		bool isActive() const { return cache != nullptr; }

		//!The list changed (another folder or tab): indices mean other files now
		void flush();
		void setContext(const char * text, int position, int total);

		void draw() override;
		void update(InputController * controller) override;

		//!\return true once per A / click on the selected entry
		bool takeActivated() { bool a = activated; activated = false; return a; }
		//!\return true once per move of browser.selIndex / pageIndex made here
		bool takeSelectionChanged() { bool c = selectionChanged; selectionChanged = false; return c; }

	private:
		static const int MAX_HITS = 16;
		struct Hit { int x, y, w, h, index; };
		//!What to draw for an entry: a texture and the size it takes in the box
		struct Picture { void * texture; int textureWidth, textureHeight; float width, height; GuiImageData * image; /*!< the cover (or default) it is; nullptr for a folder */ };
		static const int CHANNELS = 4;

		static void onMemoryReleased(void * context);
		void releaseCache();
		void select(int index);
		void requestAround();
		void updateFlowTouch(InputController * controller);
		void updateGridTouch(InputController * controller);
		bool inSwipeArea(float x, float y);
		bool onTouchTrack(float x, float y) const;
		void drawFlow(float seconds);
		void drawFlowTrack(int n);
		void drawCover3D(int index, float offset, float centerX, float floorY, bool reflection, float * bounds);
		bool pictureFor(int index, float boxW, float boxH, Picture & picture);
		void requestMissing();
		void createArt();
		void freeArt();
		void drawGrid();
		void drawEntry(int index, float centerX, float centerY, int boxW, int boxH, bool selected);
		void addHit(float centerX, float centerY, int w, int h, int index);
		void addHitRect(float left, float top, float right, float bottom, int index);
		int hitAt(int x, int y) const;
		void setTitle(GuiText * text, int & shownIndex, int index);
		static bool isUpEntry(int index);

		const int stripH;
		const int barH;
		CoverLayout layout = CoverLayout::Flow;

		std::unique_ptr<GuiImageAsyncCache> cache;
		GuiPreviewPathResolver resolver = nullptr;
		void * resolverContext = nullptr;
		bool listeningForRelease = false;

		GuiCardChrome chrome;		//!< the card, strip and bar: the same as the list's

		// content
		GuiImageData * defaultCover;
		GuiImageData * iconStar;
		GuiImage coverImage;		//!< one image object, pointed at each cover in turn while drawing
		GuiImage starImage;
		GuiShape * highlight;
		GuiShape * reflectionFade;	//!< over the reflections: from clear to the card's color
		GuiShape * trackShape;
		GuiShape * thumbShape;
		GuiShape * gridTrack;		//!< the grid's scroll bar
		GuiShape * gridThumb;
		int gridThumbHeight = 0;
		ImageRenderer * renderer = nullptr;
		void * folderTexture = nullptr;	//!< the folder and Up pictures (CoverFlowArt), plain RGBA textures
		void * upTexture = nullptr;
		GuiTrigger trigPrimary;
		GuiText * title;
		int titleIndex = -1;
		static const int GRID_LABELS = 16;	//!< most grid cells: 2 rows of 8
		int gridCols = 5;					//!< grid columns that fit the card
		GuiText * gridLabel[GRID_LABELS];
		int gridLabelIndex[GRID_LABELS];
		bool gridLabelSelected[GRID_LABELS];

		float position = 0.0f;		//!< where the flow is, in list indices (glides toward browser.selIndex)
		//! What moves the flow: it glides to the selection; a finger holds it (position follows the finger, and
		//! the selection follows position); a let-go finger flings it, and it glides again when it slows
		enum class FlowMotion { Settle, Drag, Fling };
		FlowMotion motion = FlowMotion::Settle;
		GuiScrollTouch gridScroll;				//!< scrolling the grid by touch: a drag in it, or a finger on its scroll bar
		float flingVelocity = 0.0f;			//!< covers per second
		float dragAnchor = 0.0f;				//!< position when the finger's drag began
		bool touchInside = false;				//!< the touch in progress went down on the flow
		bool touchOnTrack = false;			//!< ... on its scroll bar
		bool touchTrackHeld = false;			//!< a finger holds the scroll bar (the thumb draws held)
		int topRow = 0;				//!< first visible grid row
		int requestedIndex = -1;
		int trackX = 0, trackY = 0, trackWidth = 0, trackHeight = 0;	//!< the scroll bar on screen (flow: wide, grid: tall), for dragging
		bool trackVisible = false;
		bool dragging = false;								//!< the pointer holds the track
		bool thumbHover = false;							//!< the pointer is on the thumb
		int thumbLeft = 0, thumbTop = 0, thumbW = 0, thumbH = 0;	//!< the thumb on screen, as last drawn
		// who is driving, per controller: its pointer, once it moves or touches, until a direction is pressed
		bool usingPointer[CHANNELS] = { false, false, false, false };
		bool haveCursor[CHANNELS] = { false, false, false, false };
		int lastCursorX[CHANNELS] = { 0, 0, 0, 0 };
		int lastCursorY[CHANNELS] = { 0, 0, 0, 0 };
		float retryClock = 0.0f;
		bool retryDue = false;
		bool activated = false;
		bool selectionChanged = false;
		Hit hits[MAX_HITS];
		int hitCount = 0;
};
