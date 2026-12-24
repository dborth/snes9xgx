/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * GuiGameBrowser.h
 ***************************************************************************/
#pragma once

#include "GameBrowserView.h"

#include "libgui/Gui.h"

#include <cstddef>
#include <memory>

#include "GuiImageAsyncCache.h"

class GuiImage;
class GuiShape;
class GuiCardChrome;
class GuiCoverBrowser;
class GuiViewSwitch;


#define FILE_PAGESIZE 			8		// rows per page (MAX_RECENT, the length of the Recent list, is one page)

//!Resolves the source PNG path for a preview image, given a browser index.
//!Return false (leaving outPath untouched) if entry index has no preview image.
typedef bool (*GuiPreviewPathResolver)(void * context, int index, char * outPath, size_t outPathSize);

//!Called whenever GuiGameBrowser actually changes what target (the
//!GuiImage passed to setPreviewImage()) is showing. isDefault is true when it's the
//!built-in default image rather than the selected entry's own preview.
typedef void (*GuiPreviewImageChangedCB)(void * context, GuiImage * target, bool isDefault);

//!Display a list of files
class GuiGameBrowser : public GuiElement
{
	public:
		//!\param stripH Height of the context strip across the top of the card (0: none)
		//!\param barH Height of the bar across the bottom of the card (0: none); the owner puts the
		//!hints in it. The rows and the scrollbar use the card between the two.
		GuiGameBrowser(int w, int h, int stripH = 0, int barH = 0);
		~GuiGameBrowser();
		void resetState();
		void setFocus(int f);
		void draw() override;
		void triggerUpdate();
		void update(InputController * c);
		GuiButton * fileList[FILE_PAGESIZE];

		//!Enables an automatically-managed preview image for the currently selected/highlighted entry.
		//!Each frame, GuiGameBrowser asks resolver for the source PNG path of the selected entry
		void setPreviewImage(GuiImage * target, GuiPreviewPathResolver resolver, void * resolverContext,
		                     int capacity, int prefetchRadius, int maxImageWidth = 0, int maxImageHeight = 0,
		                     GuiPreviewImageChangedCB changedCB = nullptr, void * changedCBContext = nullptr);

		//!Forces the next update() to re-resolve and re-request the current selection's preview,
		//!and drops every cached/in-flight entry.
		void refreshPreview();

		//!Sets the strip's text (where the list is, or what it holds) and, at its right end, where the selection is in it
		//!\param position The selection's place in the list, 1 to total (0: not shown)
		void setContext(const char * text, int position, int total);

		//!Shows the list as rows (the default) or as covers. Switching away from the rows frees the
		//!preview cache (only one image cache is open at a time) and switching back rebuilds it.
		//!Everything the owner uses (fileList[] clicks, browser.selIndex, triggerUpdate(), resetState(),
		//!setContext()) works the same in every view; a click on the selected cover arrives as a click
		//!on its row.
		//!\return false if the view cannot be shown (compiled out, or not enough memory): the view is unchanged
		bool setView(GameBrowserView newView);
		GameBrowserView getView() const { return view; }
		//!Width of the card in the cover views (the list's card keeps the width given to the constructor).
		//!Set before the first setView() to a cover view.
		void setCoverCardWidth(int w) { coverCardWidth = w; }
		//!The three icons at the top right of the card ask for a view by being clicked. The owner applies it
		//!(it also has the rest of the screen to rearrange) and calls setView().
		//!\return true once per such click, with the view asked for
		bool takeViewRequest(GameBrowserView & view);
	protected:
		int stripH;
		int barH;
		int trackY;
		std::unique_ptr<GuiCardChrome> chrome;	//!< the card, its strip and its bar

		GuiText * fileListText[FILE_PAGESIZE];
		GuiShape * fileListBg[FILE_PAGESIZE];
		GuiImage * fileListIcon[FILE_PAGESIZE];

		GuiButton * arrowUpBtn;
		GuiButton * arrowDownBtn;
		GuiButton * scrollbarBoxBtn;

		GuiShape * trackShape;
		GuiShape * arrowUpShape;
		GuiShape * arrowDownShape;
		GuiShape * arrowUpGlyph;
		GuiShape * arrowDownGlyph;
		GuiShape * thumbShape;

		GuiImageData * iconFolder;
		GuiImageData * iconHomeFolder;
		GuiImageData * iconSD;
		GuiImageData * iconUSB;
		GuiImageData * iconDVD;
		GuiImageData * iconSMB;
		GuiImageData * iconStar;

		GuiTrigger * trigA;
		GuiTrigger * trigHeldA;

		int scrollTravel;		// how far the scrollbar thumb can move, in pixels
		int selectedItem;
		int numEntries;
		GuiScrollTouch scroll;		// scrolling by touch: a drag in the list, or a finger on the scrollbar
		bool listChanged;

		// Set by resetState(): the next update() lets a pointer that is over a row pick the selection,
		// instead of the first row being highlighted for a frame before the pointer takes over
		bool selectionReset = false;

		// How long the on-screen scrollbar up/down arrow has been continuously held
		// Drives the fast-scroll step size in update(). Reset to 0 whenever
		// neither arrow is held.
		float arrowHoldDuration = 0.0f;

		// preview-image support
		std::unique_ptr<GuiImageAsyncCache> previewCache;

		//! Stops and frees previewCache without ever waiting on its thread indefinitely (see tryShutdown())
		void releasePreviewCache();
		GuiImage * previewTarget = nullptr;
		GuiImageData * previewLastImage = nullptr; // last thing painted into previewTarget, so we only call setImage() on an actual change
		GuiPreviewPathResolver previewResolver = nullptr;
		void * previewResolverContext = nullptr;
		GuiPreviewImageChangedCB previewChangedCB = nullptr;
		void * previewChangedCBContext = nullptr;
		int previewRequestedIndex = -1;
		bool previewSelHasPath = false; // whether the selected entry has a preview file to load at all
		GuiImageData previewDefaultImage; // shown for entries with no preview; the panel is never left empty
		void showPreview(GuiImageData * img, bool isDefault);

		// what setPreviewImage() was given, so the cache can be rebuilt after a cover view
		int previewCapacity = 0;
		int previewRadius = 0;
		int previewMaxWidth = 0;
		int previewMaxHeight = 0;
		void restorePreviewCache();

		// cover views
		GameBrowserView view = GameBrowserView::List;
		GuiCoverBrowser * covers = nullptr;
		GuiViewSwitch * viewSwitch = nullptr;
		void placeViewSwitch(int cardWidth);
		int coverCardWidth = 0;
		void leaveCoverView();
		void updateCoverView(InputController * controller);
};
