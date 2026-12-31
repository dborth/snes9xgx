/****************************************************************************
 * libgui
 * Daryl Borth 2026
 * GuiTooltip.h
 *
 * A short label in a bubble that appears beside a control after it has been
 * pointed at (or highlighted) for a moment.
 ***************************************************************************/
#pragma once

//!A short label in a bubble beside a control, shown after the control has been pointed at or highlighted for a
//!moment. Give one to a button and there is nothing else to do:
//!\code
//!GuiTooltip musicTip("Music");
//!musicButton.setTooltip(&musicTip);
//!\endcode
//!The button reports to it as it is drawn, and it is drawn after the rest of the screen (by the root GuiWindow),
//!so it lies over the control's neighbors and under anything the application draws afterwards, such as the pointer.
//!It takes no input. It opens on the side asked for (above, by default), on the other side when there is no room,
//!and always stays on the screen.
//!
//!Other elements can have one too: call track() each frame the element is drawn.
//!\ingroup grp_core
class GuiTooltip : public GuiElement
{
	public:
		//!The side of the control the bubble opens on
		enum class SIDE { ABOVE, BELOW };

		//!Where a bubble goes: its top-left corner, the side it ended up on, and the x of its tail's left edge
		//!relative to the bubble
		struct Position { int x, y; SIDE side; int tailX; };

		enum
		{
			DEFAULT_DELAY = 30,	//!< Frames before it appears
			TAIL_W = 12,		//!< Width of the tail
			TAIL_H = 6			//!< How far the tail sticks out of the bubble
		};

		//!\param text Message ID, translated as GuiText does
		explicit GuiTooltip(const char * text = "");
		~GuiTooltip();
		GuiTooltip(const GuiTooltip&) = delete;
		GuiTooltip& operator=(const GuiTooltip&) = delete;

		//!Sets the text. An empty text shows nothing.
		void setText(const char * t);
		//!Frames the control must stay highlighted before the tooltip appears
		void setDelay(int frames) { delay = frames; }
		//!The preferred side
		void setSide(SIDE s) { side = s; }
		void setFontSize(int px) { label.setFontSize(px); }
		//!Restyles the bubble. `tail` is the color of its tail and `ink` the color of its text.
		void setColors(const GuiShapeStyle& bubbleStyle, PixelColor tail, PixelColor ink);
		//!Shows or hides the tail (shown by default)
		void setTail(bool on) { hasTail = on; }
		void resetText() override;

		//!Call each frame `anchor` is drawn, with whether it is pointed at or highlighted. One tooltip may be
		//!shared by several controls: the first to be highlighted keeps it until it lets go.
		void track(GuiElement& anchor, bool active);
		//!Whether it is due on screen this frame
		bool isShowing() const { return showing; }

		//!Draws the bubble where track() last put it
		void draw() override;

		//!Draws the tooltips that came due this frame. The root GuiWindow calls this after its children.
		static void drawPending();

		//!Places a `w` x `h` bubble beside the rectangle `ax`,`ay`,`aw`,`ah`: centered on it, on the preferred side
		//!if it fits there, else on the other, and kept on a `screenW` x `screenH` screen
		static Position place(int ax, int ay, int aw, int ah, int w, int h, int screenW, int screenH, SIDE preferred);

	private:
		void unqueue();

		GuiShape bubble;
		GuiShape tail;
		GuiText label;
		PixelColor tailColor;
		SIDE side;
		SIDE shownSide;
		bool hasTail;
		bool showing;
		int delay;
		GuiElement * owner;		//!< The control it is timing; only compared, never dereferenced
		uint32_t since;			//!< Frame the owner was first highlighted
		uint32_t lastFrame;		//!< Frame the owner last reported
};
