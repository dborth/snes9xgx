/****************************************************************************
 * Platform Abstraction Layer
 * Daryl Borth 2026
 * ViewTransform.h
 *
 * Where the design canvas lands on a render target. Canvas units are square
 * on screen: the canvas is 480 units high and as wide as the display's shape
 * asks for (640 on 4:3, 856 on 16:9). A driver applies this once, as its
 * viewport, and everything drawn in canvas units follows.
 *
 * Header only, no platform code.
 ***************************************************************************/
#pragma once

#include <cmath>

//!The shape of the screen the picture is shown on
//!\ingroup grp_pal
enum class DisplayAspect
{
	Auto,     //!<ask the system. A GameCube cannot know, and takes 4:3
	Standard, //!<4:3
	Wide      //!<16:9
};

//!Places a canvas on a render target.
//!\ingroup grp_pal
struct ViewTransform
{
	int canvasWidth = 640;   //!<design units
	int canvasHeight = 480;  //!<design units
	int targetWidth = 640;   //!<render target pixels
	int targetHeight = 480;  //!<render target pixels
	float x = 0.0f;          //!<left of the canvas in target pixels (whole; negative when it overhangs)
	float y = 0.0f;          //!<top of the canvas in target pixels (whole)
	float width = 640.0f;    //!<canvas width in target pixels
	float height = 480.0f;   //!<canvas height in target pixels
	float scaleX = 1.0f;     //!<target pixels per design unit
	float scaleY = 1.0f;     //!<target pixels per design unit

	//!\return 4/3 or 16/9, or `detected` for DisplayAspect::Auto
	static float AspectOf(DisplayAspect aspect, float detected)
	{
		if(aspect == DisplayAspect::Standard)
			return 4.0f / 3.0f;
		if(aspect == DisplayAspect::Wide)
			return 16.0f / 9.0f;
		return detected;
	}

	//!The canvas width for a display shape: its height times the aspect, rounded up to a
	//!multiple of 8, and kept between 4:3 and 16:9. A height of 480 gives 640 on 4:3,
	//!768 on 16:10 and 856 on 16:9.
	static int CanvasWidth(int canvasHeight, float displayAspect)
	{
		const float narrowest = canvasHeight * (4.0f / 3.0f);
		const float widest = canvasHeight * (16.0f / 9.0f);
		float ideal = canvasHeight * displayAspect;
		if(ideal < narrowest)
			ideal = narrowest;
		if(ideal > widest)
			ideal = widest;
		return (int)std::ceil(ideal / 8.0f - 0.01f) * 8;
	}

	//!Fits a canvas onto a target of targetWidth x targetHeight pixels which is shown
	//!with the shape `displayAspect` (so its pixels need not be square). The canvas
	//!fills the height. A canvas up to 8 units wider than the screen overhangs it
	//!equally on both sides; a screen narrower than that shrinks the canvas, and a
	//!wider one leaves bars at the sides.
	static ViewTransform Fit(int canvasWidth, int canvasHeight, int targetWidth, int targetHeight, float displayAspect)
	{
		ViewTransform t;
		t.canvasWidth = canvasWidth;
		t.canvasHeight = canvasHeight;
		t.targetWidth = targetWidth;
		t.targetHeight = targetHeight;

		// Displayed width of one target pixel over its height. 854x480 and the
		// like are square pixels that do not quite divide into 16:9
		float pixelAspect = displayAspect * targetHeight / targetWidth;
		if(std::fabs(pixelAspect - 1.0f) < 0.01f)
			pixelAspect = 1.0f;

		t.scaleY = (float)targetHeight / canvasHeight;
		t.scaleX = t.scaleY / pixelAspect;

		if(canvasWidth * t.scaleX > targetWidth + 8.0f * t.scaleX)
		{
			const float shrink = targetWidth / (canvasWidth * t.scaleX);
			t.scaleX *= shrink;
			t.scaleY *= shrink;
		}

		t.width = canvasWidth * t.scaleX;
		t.height = canvasHeight * t.scaleY;
		t.x = std::floor((targetWidth - t.width) * 0.5f + 0.5f);
		t.y = std::floor((targetHeight - t.height) * 0.5f + 0.5f);
		return t;
	}

	//!Maps a position on the screen, as fractions (0..1) of the target, to design
	//!units, clamped to the canvas
	void toCanvas(float u, float v, float& canvasX, float& canvasY) const
	{
		canvasX = scaleX > 0.0f ? (u * targetWidth - x) / scaleX : 0.0f;
		canvasY = scaleY > 0.0f ? (v * targetHeight - y) / scaleY : 0.0f;
		canvasX = canvasX < 0.0f ? 0.0f : (canvasX > canvasWidth ? (float)canvasWidth : canvasX);
		canvasY = canvasY < 0.0f ? 0.0f : (canvasY > canvasHeight ? (float)canvasHeight : canvasY);
	}
};
