/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * GuiElement.h
 ***************************************************************************/
#pragma once

#include <vector>
#include <cstdint>

#define MAX_TRIGGERS 5

typedef void (*UpdateCallback)(void * e);

class GuiTrigger;
class GuiWindow;
class InputController;

//!Vertical alignment of a GuiElement relative to its parent.
//!\ingroup grp_core
enum class ALIGN_V {
	TOP,
	BOTTOM,
	MIDDLE
};

//!Horizontal alignment of a GuiElement relative to its parent.
//!\ingroup grp_core
enum class ALIGN_H {
	LEFT,
	RIGHT,
	CENTRE
};

//!Interaction state of a GuiElement (default, selected, clicked, held, disabled).
//!\ingroup grp_core
enum class STATE {
	DEFAULT,
	SELECTED,
	CLICKED,
	HELD,
	DISABLED
};

//!Bitmask of transition effects (slide, fade, scale, color) applied to a GuiElement.
//!\ingroup grp_core
enum EFFECT {
	SLIDE_TOP = (1u << 0),
	SLIDE_BOTTOM = (1u << 1),
	SLIDE_RIGHT = (1u << 2),
	SLIDE_LEFT = (1u << 3),
	SLIDE_IN = (1u << 4),
	SLIDE_OUT = (1u << 5),
	FADE = (1u << 6),
	SCALE = (1u << 7),
	COLOR_TRANSITION = (1u << 8)
};

//!Primary GUI class. Most other classes inherit from this class.
//!\ingroup grp_core
class GuiElement
{
	public:
		//!Constructor
		GuiElement();
		//!Destructor
		virtual ~GuiElement();
		//!Set the element's parent
		//!\param e Pointer to parent element
		void setParent(GuiElement * e);
		//!Gets the element's parent
		//!\return Pointer to parent element
		GuiElement * getParent();
		//!Removes the specified child
		virtual void remove(GuiElement*) {}
		//!Whether to notify parent on destruction to allow removal
		void setRemoveOnDestroy(bool autoRemove) { removeOnDestroy = autoRemove; }
		//!Gets the current leftmost coordinate of the element
		//!Considers horizontal alignment, x offset, width, and parent element's GetLeft() / GetWidth() values
		//!\return left coordinate
		int getLeft();
		//!Gets the current topmost coordinate of the element
		//!Considers vertical alignment, y offset, height, and parent element's GetTop() / GetHeight() values
		//!\return top coordinate
		int getTop();
		//!Gets the horizontal alignment, respective to the parent element
		ALIGN_H getAlignmentHor() { return alignmentHor; }
		//!When this is a button's image: how far in from each end of it the button's label must stay clear. A button
		//!whose image returns 0 or more stretches to fit its label (see GuiButton::setAutoFit()). The default, -1,
		//!is an image that is not meant to be stretched.
		virtual int getLabelInset() { return -1; }
		//!Sets the minimum y offset of the element
		//!\param y Y offset
		void setMinY(int y);
		//!Gets the minimum y offset of the element
		//!\return Minimum Y offset
		int getMinY();
		//!Sets the maximum y offset of the element
		//!\param y Y offset
		void setMaxY(int y);
		//!Gets the maximum y offset of the element
		//!\return Maximum Y offset
		int getMaxY();
		//!Sets the minimum x offset of the element
		//!\param x X offset
		void setMinX(int x);
		//!Gets the minimum x offset of the element
		//!\return Minimum X offset
		int getMinX();
		//!Sets the maximum x offset of the element
		//!\param x X offset
		void setMaxX(int x);
		//!Gets the maximum x offset of the element
		//!\return Maximum X offset
		int getMaxX();
		//!Gets the current width of the element. Does not currently consider the scale
		//!\return width
		int getWidth();
		//!Gets the height of the element. Does not currently consider the scale
		//!\return height
		int getHeight();
		//!Sets the size (width/height) of the element
		//!\param w Width of element
		//!\param h Height of element
		void setSize(int w, int h);
		//!Checks whether or not the element is visible
		//!\return true if visible, false otherwise
		bool isVisible();
		//!Checks whether or not the element is selectable
		//!\return true if selectable, false otherwise
		bool isSelectable();
		//!Checks whether or not the element is clickable
		//!\return true if clickable, false otherwise
		bool isClickable();
		//!Checks whether or not the element is holdable
		//!\return true if holdable, false otherwise
		bool isHoldable();
		//!Sets whether or not the element is selectable
		//!\param s Selectable
		void setSelectable(bool s);
		//!Sets whether or not the element is clickable
		//!\param c Clickable
		void setClickable(bool c);
		//!Sets whether or not the element is holdable
		//!\param h Holdable
		void setHoldable(bool h);
		//!Gets the element's current state
		//!\return state
		STATE getState();
		//!Gets the controller channel that last changed the element's state
		//!\return Channel number (0-3, -1 = no channel)
		int getStateChan();
		//!Sets the element's alpha value
		//!\param a alpha value
		void setAlpha(int a);
		//!Gets the element's alpha value
		//!Considers alpha, alphaDyn, and the parent element's GetAlpha() value
		//!\return alpha
		int getAlpha();
		//!Sets the element's x and y scale
		//!\param s scale (1 is 100%)
		void setScale(float s);
		//!Sets the element's x scale
		//!\param s scale (1 is 100%)
		void setScaleX(float s);
		//!Sets the element's y scale
		//!\param s scale (1 is 100%)
		void setScaleY(float s);
		//!Sets the element's x and y scale, using the provided max width/height
		//!\param w Maximum width
		//!\param h Maximum height
		void setScale(int w, int h);
		//!Gets the element's current scale
		//!Considers scale, scaleDyn, and the parent element's GetScale() value
		float getScale();
		//!Gets the element's current x scale
		//!Considers scale, scaleDyn, and the parent element's GetScale() value
		float getScaleX();
		//!Gets the element's current y scale
		//!Considers scale, scaleDyn, and the parent element's GetScale() value
		float getScaleY();
		//!Set a new GuiTrigger for the element
		//!\param t Pointer to GuiTrigger
		void setTrigger(GuiTrigger * t);
		//!\overload
		//!\param i Index of trigger array to set
		//!\param t Pointer to GuiTrigger
		void setTrigger(uint8_t i, GuiTrigger * t);
		//!Checks whether rumble was requested by the element
		//!\return true is rumble was requested, false otherwise
		bool isRumble();
		//!Sets whether or not the element is requesting a rumble event
		//!\param r true if requesting rumble, false if not
		void setRumble(bool r);
		//!Gives the haptic pulse of a touch tap, if this element has rumble on and the controller just tapped. A widget that
		//!handles a tap itself calls it where it acts on it (a GuiButton does it on its own click).
		//!\param controller the controller whose update() this is called from
		void pulseTap(InputController * controller);
		//!Set an effect for the element
		//!\param e Effect to enable
		//!\param a Amount of the effect (usage varies on effect)
		//!\param t Target amount of the effect (usage varies on effect)
		void setEffect(int e, int a, int t=0);
		//!Sets an effect to be enabled on wiimote cursor over
		//!\param e Effect to enable
		//!\param a Amount of the effect (usage varies on effect)
		//!\param t Target amount of the effect (usage varies on effect)
		void setEffectOnOver(int e, int a, int t=0);
		//!Shortcut to SetEffectOnOver(EFFECT::SCALE, 4, percent)
		//!\param percent Size when highlighted, as a percentage of normal
		void setEffectGrow(int percent = 110);
		//!Gets the current element effects
		//!\return element effects
		int getEffect();
		//!Checks whether the specified coordinates are within the element's boundaries
		//!\param x X coordinate
		//!\param y Y coordinate
		//!\return true if contained within, false otherwise
		bool isInside(int x, int y);
		//!Sets the element's position
		//!\param x X coordinate
		//!\param y Y coordinate
		void setPosition(int x, int y);
		//!Updates the element's effects (dynamic values)
		//!Called by Draw(), used for animation purposes
		void updateEffects();
		//!Sets a function to called after after Update()
		//!Callback function can be used to response to changes in the state of the element, and/or update the element's attributes
		void setUpdateCallback(UpdateCallback u);
		//!Checks whether the element is in focus
		//!\return true if element is in focus, false otherwise
		int isFocused();
		//!Sets the element's visibility
		//!\param v Visibility (true = visible)
		virtual void setVisible(bool v);
		//!Sets the element's focus
		//!\param f Focus (true = in focus)
		virtual void setFocus(int f);
		//!Sets the element's state
		//!\param s State (STATE::DEFAULT, STATE::SELECTED, STATE::CLICKED, STATE::DISABLED)
		//!\param c Controller channel (0-3, -1 = none)
		virtual void setState(STATE s, int c = -1);
		//!Resets the element's state to STATE::DEFAULT
		virtual void resetState();
		//!Gets whether or not the element is in STATE::SELECTED
		//!\return true if selected, false otherwise
		virtual int getSelected();
		//!Sets the element's alignment respective to its parent element
		//!\param hor Horizontal alignment (LEFT, RIGHT, CENTRE)
		//!\param vert Vertical alignment (TOP, BOTTOM, MIDDLE)
		virtual void setAlignment(ALIGN_H hor, ALIGN_V vert);
		//!Layout protocol: how a layout container (GuiRow, GuiColumn, GuiGrid, GuiOverlay)
		//!asks about and arranges its children. The defaults suit any element with a size.
		//!Gets the size the element wants when laid out (default: its width and height)
		virtual void getNaturalSize(int& w, int& h);
		//!Places the element so its top-left corner is at (x, y) relative to its parent's
		//!top-left (default: LEFT/TOP alignment plus an offset)
		virtual void setLayoutPosition(int x, int y);
		//!Gives the element a size chosen by a container (default: sets width and height)
		virtual void setLayoutSize(int w, int h);
		//!Brings the element's own layout up to date. Containers call this on their children
		//!first, so nested layouts settle in a single pass (default: nothing to do).
		virtual void layout();
		//!Appends the elements that selection can move between (default: this element;
		//!layout containers add their children instead, so the D-pad moves through them)
		virtual void collectNavigable(std::vector<GuiElement*>& out);
		//!Called when the language has changed, to obtain new text values for all text elements
		virtual void resetText();
		//!Called constantly to allow the element to respond to the current input data
		//!\param c Pointer to a InputController, containing the current input data
		virtual void update(InputController * c);
		//!Called constantly to redraw the element
		virtual void draw() = 0;
		//!Attempts to cast this element as a GuiWindow (default implementation returns nullptr)
		//!\return Pointer to GuiWindow if this element is a window, nullptr otherwise
		virtual GuiWindow* getAsWindow() { return nullptr; }
	protected:
		GuiTrigger * trigger[MAX_TRIGGERS]; //!< GuiTriggers (input actions) that this element responds to
		UpdateCallback updateCB; //!< Callback function to call when this element is updated
		GuiElement * parentElement; //!< Parent element
		bool removeOnDestroy; //!< Whether to instruct parent to remove this element when it is destroyed
		int focus; //!< Element focus (-1 = focus disabled, 0 = not focused, 1 = focused)
		int width; //!< Element width
		int height; //!< Element height
		int xoffset; //!< Element X offset
		int yoffset; //!< Element Y offset
		int ymin; //!< Element's min Y offset allowed
		int ymax; //!< Element's max Y offset allowed
		int xmin; //!< Element's min X offset allowed
		int xmax; //!< Element's max X offset allowed
		int xoffsetDyn; //!< Element X offset, dynamic (added to xoffset value for animation effects)
		int yoffsetDyn; //!< Element Y offset, dynamic (added to yoffset value for animation effects)
		int alpha; //!< Element alpha value (0-255)
		int alphaDyn; //!< Element alpha, dynamic (multiplied by alpha value for blending/fading effects)
		float xscale; //!< Element X scale (1 = 100%)
		float yscale; //!< Element Y scale (1 = 100%)
		float scaleDyn; //!< Element scale, dynamic (multiplied by alpha value for blending/fading effects)
		int effects; //!< Currently enabled effect(s). 0 when no effects are enabled
		int effectAmount; //!< Effect amount. Used by different effects for different purposes
		int effectTarget; //!< Effect target amount. Used by different effects for different purposes
		int effectsOver; //!< Effects to enable when wiimote cursor is over this element. Copied to effects variable on over event
		int effectAmountOver; //!< EffectAmount to set when wiimote cursor is over this element
		int effectTargetOver; //!< EffectTarget to set when wiimote cursor is over this element
		ALIGN_H alignmentHor; //!< Horizontal element alignment, respective to parent element (LEFT, RIGHT, CENTRE)
		ALIGN_V alignmentVert; //!< Horizontal element alignment, respective to parent element (TOP, BOTTOM, MIDDLE)
		STATE state; //!< Element state (DEFAULT, SELECTED, CLICKED, DISABLED)
		int stateChan; //!< Which controller channel is responsible for the last change in state
		bool selectable; //!< Whether or not this element selectable (can change to SELECTED state)
		bool clickable; //!< Whether or not this element is clickable (can change to CLICKED state)
		bool holdable; //!< Whether or not this element is holdable (can change to HELD state)
		bool visible; //!< Visibility of the element. If false, Draw() is skipped
		bool rumble; //!< Wiimote rumble (on/off) - set to on when this element requests a rumble event
};
