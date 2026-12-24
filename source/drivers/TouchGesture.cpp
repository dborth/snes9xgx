/****************************************************************************
 * Platform Abstraction Layer
 * Daryl Borth 2026
 * TouchGesture.cpp
 ***************************************************************************/

#include <cmath>
#include "TouchGesture.h"

void TouchRecognizer::push(float x, float y)
{
	Sample& s = samples[head];
	s.x = x;
	s.y = y;
	s.t = clock;
	head = (head + 1) % SAMPLES;
	if(count < SAMPLES)
		count++;
}

void TouchRecognizer::measureVelocity()
{
	g.vx = g.vy = 0.0f;
	if(count < 2)
		return;

	const Sample& newest = samples[(head + SAMPLES - 1) % SAMPLES];
	const Sample* oldest = &newest;
	for(int i = 2; i <= count; i++)
	{
		const Sample& s = samples[(head + SAMPLES - i) % SAMPLES];
		if(newest.t - s.t > tuning.velocityWindow)
			break;
		oldest = &s;
	}

	const float span = newest.t - oldest->t;
	if(span > 0.0001f)
	{
		g.vx = (newest.x - oldest->x) / span;
		g.vy = (newest.y - oldest->y) / span;
	}
}

void TouchRecognizer::begin(const TouchPoint& p)
{
	g.active = true;
	g.dragging = false;
	g.x = g.startX = p.x;
	g.y = g.startY = p.y;
	g.dragOriginX = g.dragOriginY = 0.0f;
	g.totalDx = g.totalDy = 0.0f;
	g.vx = g.vy = 0.0f;
	g.duration = 0.0f;
	g.dragHorizontal = false;
	g.owner = nullptr;
	g.began = true;
	swallow = false;
	count = 0;
	head = 0;
	clock = 0.0f;
	push(p.x, p.y);
}

void TouchRecognizer::advance(const TouchPoint& p, float dt)
{
	g.dx = p.x - g.x;
	g.dy = p.y - g.y;
	g.x = p.x;
	g.y = p.y;
	g.totalDx = g.x - g.startX;
	g.totalDy = g.y - g.startY;
	g.duration += dt;
	clock += dt;
	push(g.x, g.y);
	measureVelocity();

	if(!g.dragging)
	{
		const float slop = tuning.slop;
		if(g.totalDx * g.totalDx + g.totalDy * g.totalDy > slop * slop)
		{
			g.dragging = true;
			g.dragBegan = true;
			g.dragOriginX = g.x;
			g.dragOriginY = g.y;
			g.dragHorizontal = std::fabs(g.totalDx) >= std::fabs(g.totalDy);
		}
	}
}

void TouchRecognizer::finish(bool cancelled)
{
	g.ended = true;
	if(g.dragging)
		g.dragEnded = true;
	else if(!cancelled && !swallow)
		g.tapped = true;
	g.active = false;
}

bool TouchRecognizer::claimDrag(const void* who, bool horizontal, bool vertical)
{
	if(!who || !g.active || !g.dragging)
		return false;
	if(g.owner)
		return g.owner == who;
	if(g.dragHorizontal ? !horizontal : !vertical)
		return false;
	g.owner = who;
	return true;
}

void TouchRecognizer::update(const TouchPoint* point, float deltaTime)
{
	const bool wasShown = g.pointerShown;
	const bool tappedLast = g.tapped;

	g.began = g.tapped = g.tapReleased = g.dragBegan = g.dragEnded = g.ended = false;
	g.dx = g.dy = 0.0f;

	// What lasted through the frame the touch ended goes now
	if(!g.active)
	{
		g.owner = nullptr;
		g.dragging = false;
		g.vx = g.vy = 0.0f;
	}
	g.tapReleased = tappedLast;

	TouchPhase phase = point ? point->phase : TouchPhase::None;
	if(g.active && phase == TouchPhase::None)
		phase = TouchPhase::Cancelled; // the driver stopped reporting the contact

	switch(phase)
	{
		case TouchPhase::Began:
			begin(*point);
			break;
		case TouchPhase::Moved:
		case TouchPhase::Stationary:
			if(!g.active)
				begin(*point); // Began was missed
			else
				advance(*point, deltaTime);
			break;
		case TouchPhase::Ended:
			if(g.active)
			{
				advance(*point, deltaTime);
				finish(false);
			}
			break;
		case TouchPhase::Cancelled:
			if(g.active)
				finish(true);
			break;
		case TouchPhase::None:
			break;
	}

	// The legacy pointer
	bool show = false;
	if(g.tapped)
	{
		show = true;
		g.pointerX = g.x;
		g.pointerY = g.y;
	}
	else if(g.active && !g.dragging)
	{
		show = true;
		g.pointerX = g.x;
		g.pointerY = g.y;
	}
	g.pointerShown = show;
	// A tap is over on the frame it clicks: whatever is on screen next (the click may have changed it) sees
	// neither a pointer nor a pointer going away, which would drop its preselected element
	g.pointerLost = wasShown && !show && !tappedLast;
}
