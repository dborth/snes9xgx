/****************************************************************************
 * Platform Abstraction Layer
 * Daryl Borth 2026
 * TouchGesture.h
 *
 * Turns the primary finger's per-frame TouchPoint into gestures: a tap (lifted
 * without having moved past the slop) or a drag (moved past it), with deltas and
 * release velocity. Platform-agnostic: it reads no hardware and includes no
 * platform header, so it runs on a host.
 *
 * It also decides what the legacy pointer does, so existing widgets keep working
 * without knowing about touch:
 *  - while the finger is down and undecided, the pointer is shown (hover/pressed look)
 *  - a tap shows the pointer at the lift position and presses A for that one frame
 *    (the click happens on release, never on touch-down); the next frame only
 *    releases A, so a screen the click opened never sees the finger
 *  - once the finger drags, the pointer is hidden from everything; the element that
 *    claimed the drag reads the gesture directly
 ***************************************************************************/
#pragma once

#include "InputData.h"

//!Thresholds in one place, to be tuned on hardware. Distances are design-canvas pixels (640 wide).
struct TouchTuning {
	float slop;            //!< how far the finger may wander and still be a tap
	float velocityWindow;  //!< seconds of recent movement the release velocity is measured over
	TouchTuning() : slop(12.0f), velocityWindow(0.1f) {}
};

//!The state of the touch this frame. Edge flags are true for one frame only.
struct TouchGesture {
	bool active;          //!< a finger is down (false on the frame it lifts)
	bool dragging;        //!< it has moved past the slop (stays true on the frame the drag ends)
	float x, y;           //!< where the finger is (on the frame it lifts: where it lifted)
	float startX, startY; //!< where it went down
	float dragOriginX, dragOriginY; //!< where it was when the drag began: drag from here to avoid a jump by the slop
	float dx, dy;         //!< movement since last frame
	float totalDx, totalDy; //!< movement since it went down
	float vx, vy;         //!< canvas pixels per second over the last velocityWindow; on the frame it lifts, the release velocity
	float duration;       //!< seconds since it went down
	bool dragHorizontal;  //!< the drag began mostly sideways (else mostly vertical)

	bool began;           //!< the finger went down this frame
	bool tapped;          //!< it lifted without dragging: the click frame
	bool tapReleased;     //!< the frame after a tap: A is released
	bool dragBegan;       //!< it crossed the slop this frame
	bool dragEnded;       //!< a drag finished this frame (x/y/vx/vy are the release values)
	bool ended;           //!< the touch finished this frame, as a tap or a drag

	bool pointerShown;    //!< the legacy pointer should be reported, at pointerX/Y
	bool pointerLost;     //!< it was shown last frame and is not now, other than after a tap (a touch hover must be cleared)
	float pointerX, pointerY;

	const void* owner;    //!< who claimed the drag (see TouchRecognizer::claimDrag), or null

	TouchGesture() :
		active(false), dragging(false), x(0), y(0), startX(0), startY(0), dragOriginX(0), dragOriginY(0),
		dx(0), dy(0), totalDx(0), totalDy(0), vx(0), vy(0), duration(0), dragHorizontal(false),
		began(false), tapped(false), tapReleased(false), dragBegan(false), dragEnded(false), ended(false),
		pointerShown(false), pointerLost(false), pointerX(0), pointerY(0), owner(nullptr) {}
};

class TouchRecognizer {
	public:
		TouchRecognizer() : count(0), head(0), clock(0.0f), swallow(false) {}

		TouchTuning tuning;

		//!Advances one frame. \param point the primary finger this frame (null or phase None: no contact)
		//!\param deltaTime seconds since the last frame
		void update(const TouchPoint* point, float deltaTime);

		const TouchGesture& gesture() const { return g; }

		//!A drag-capable element claims the drag in progress. Only one element can: the first to ask, and only
		//!when the drag runs along an axis it takes (horizontal and/or vertical). It keeps it until the
		//!frame after the touch ends. \return true if who owns the drag now
		bool claimDrag(const void* who, bool horizontal, bool vertical);

		//!The touch in progress has already been used for something (it stopped a fling, say): when it ends it
		//!is not a tap, so nothing is clicked or fired by it. Has no effect on a drag, or once the touch is over.
		void swallowTap() { if(g.active) swallow = true; }

		void reset() { g = TouchGesture(); count = 0; head = 0; clock = 0.0f; swallow = false; }

	private:
		struct Sample { float x, y, t; };
		static const int SAMPLES = 8;

		void begin(const TouchPoint& p);
		void advance(const TouchPoint& p, float dt);
		void finish(bool cancelled);
		void push(float x, float y);
		void measureVelocity();

		TouchGesture g;
		Sample samples[SAMPLES];
		int count, head;
		float clock;
		bool swallow;
};
