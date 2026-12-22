/****************************************************************************
 * Platform Abstraction Layer
 * Daryl Borth 2026
 * InputTouch.h
 *
 * What a touch driver needs: mapping a panel's pixels onto the design canvas,
 * and turning the contacts a panel reports each frame into one TouchPoint
 * with a phase. Header only, no platform code.
 ***************************************************************************/
#pragma once

#include <cmath>
#include "InputData.h"
#include "ViewTransform.h"

//!Maps a position on a touch panel (rawW x rawH native units) onto the design canvas, clamped to it.
//!Every touch driver goes through this, so bars or overhang around the canvas are handled in one place.
//!\param view Where the canvas sits on the screen the panel covers
static inline void TouchMapToCanvas(float rawX, float rawY, float panelW, float panelH,
	const ViewTransform& view, float& x, float& y)
{
	const float u = panelW > 0.0f ? rawX / panelW : 0.0f;
	const float v = panelH > 0.0f ? rawY / panelH : 0.0f;
	view.toCanvas(u, v, x, y);
}

//!One contact a panel reports this frame, already in canvas pixels
struct TouchSample {
	int32_t id;
	float x, y;
};

//!Follows the primary finger. The first contact to arrive is the primary one; the session ends when it
//!lifts, and any other finger still down is ignored until all are up, so a second finger can never take
//!over a touch or make it jump.
class TouchTracker {
	public:
		TouchTracker() : active(false), ignoreUntilClear(false), primaryId(0), lastX(0.0f), lastY(0.0f) {}

		void reset() { active = false; ignoreUntilClear = false; }

		//!\param samples every contact on the panel this frame (may be null if count is 0)
		//!\return the primary finger's point, or phase None when there is none this frame
		TouchPoint update(const TouchSample* samples, int count)
		{
			TouchPoint p;

			if(!active)
			{
				if(ignoreUntilClear)
				{
					if(count == 0)
						ignoreUntilClear = false;
					return p;
				}
				if(count > 0)
				{
					active = true;
					primaryId = samples[0].id;
					lastX = samples[0].x;
					lastY = samples[0].y;
					p.id = primaryId;
					p.x = lastX;
					p.y = lastY;
					p.phase = TouchPhase::Began;
				}
				return p;
			}

			const TouchSample* found = nullptr;
			for(int i = 0; i < count; i++)
			{
				if(samples[i].id == primaryId)
				{
					found = &samples[i];
					break;
				}
			}

			p.id = primaryId;
			if(found)
			{
				const bool moved = std::fabs(found->x - lastX) > 0.01f || std::fabs(found->y - lastY) > 0.01f;
				lastX = found->x;
				lastY = found->y;
				p.x = lastX;
				p.y = lastY;
				p.phase = moved ? TouchPhase::Moved : TouchPhase::Stationary;
			}
			else
			{
				p.x = lastX;
				p.y = lastY;
				p.phase = TouchPhase::Ended;
				active = false;
				ignoreUntilClear = count > 0;
			}
			return p;
		}

	private:
		bool active;
		bool ignoreUntilClear;
		int32_t primaryId;
		float lastX, lastY;
};
