/****************************************************************************
 * Snes9x GX
 *
 * CoverFlowArt.h
 *
 * The folder and "Up One Level" pictures of the cover views, drawn into an RGBA
 * buffer (straight alpha, edges anti-aliased by sampling), so they are textures like
 * the covers and tilt, reflect and fade with them. Plain functions: tested on a PC.
 ***************************************************************************/
#pragma once

#include <cmath>
#include <cstdint>

namespace CoverFlowArt
{
	static const int WIDTH = 128;
	static const int HEIGHT = 92;

	//!Whether the point is inside a rectangle whose corners have these radii (top left, top right, bottom right, bottom left)
	static inline bool InRoundedRect(float px, float py, float x0, float y0, float x1, float y1, float rtl, float rtr, float rbr, float rbl)
	{
		if(px < x0 || px > x1 || py < y0 || py > y1)
			return false;
		const float midX = (x0 + x1) * 0.5f, midY = (y0 + y1) * 0.5f;
		const float r = px < midX ? (py < midY ? rtl : rbl) : (py < midY ? rtr : rbr);
		if(r <= 0.0f)
			return true;
		// only the corner squares can cut anything off
		const float cx = px < midX ? x0 + r : x1 - r;
		const float cy = py < midY ? y0 + r : y1 - r;
		const bool inCornerX = px < midX ? px < cx : px > cx;
		const bool inCornerY = py < midY ? py < cy : py > cy;
		if(!inCornerX || !inCornerY)
			return true;
		return (px - cx) * (px - cx) + (py - cy) * (py - cy) <= r * r;
	}

	static inline bool InTriangle(float px, float py, float ax, float ay, float bx, float by, float cx, float cy)
	{
		const float d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by);
		const float d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy);
		const float d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
		const bool neg = d1 < 0 || d2 < 0 || d3 < 0;
		const bool pos = d1 > 0 || d2 > 0 || d3 > 0;
		return !(neg && pos);
	}

	//!A folder: a body with a tab on its top left. The top left corner (the tab's, and the body's under it) is
	//!square; the tab's top right and the body's other corners are rounded.
	static inline bool InFolder(float x, float y, float w, float h)
	{
		const float r = h * 0.08f;
		const bool body = InRoundedRect(x, y, w * 0.10f, h * 0.28f, w * 0.90f, h * 0.88f, 0.0f, r, r, r);
		const bool tab = InRoundedRect(x, y, w * 0.10f, h * 0.14f, w * 0.46f, h * 0.34f, 0.0f, r, 0.0f, 0.0f);
		return body || tab;
	}

	static inline bool InPlate(float x, float y, float w, float h)
	{
		const float r = h * 0.12f;
		return InRoundedRect(x, y, w * 0.18f, h * 0.06f, w * 0.82f, h * 0.94f, r, r, r, r);
	}

	//!An up arrow, one shape: the head and the shaft overlap, so no seam shows between them
	static inline bool InUpArrow(float x, float y, float w, float h)
	{
		const bool head = InTriangle(x, y, w * 0.5f, h * 0.20f, w * 0.30f, h * 0.50f, w * 0.70f, h * 0.50f);
		const bool shaft = x >= w * 0.435f && x <= w * 0.565f && y >= h * 0.44f && y <= h * 0.78f;
		return head || shaft;
	}

	//!Renders a shape into rgba (w x h x 4) with the given color, 4 x 4 samples per pixel for the edges.
	//!Pixels outside the shape are transparent but carry its color, so filtering does not darken the edges.
	template <typename Inside>
	static inline void Render(uint8_t * rgba, int w, int h, uint8_t r, uint8_t g, uint8_t b, Inside inside)
	{
		for(int y = 0; y < h; y++)
		{
			for(int x = 0; x < w; x++)
			{
				int hit = 0;
				for(int sy = 0; sy < 4; sy++)
					for(int sx = 0; sx < 4; sx++)
						hit += inside(x + (sx + 0.5f) / 4.0f, y + (sy + 0.5f) / 4.0f) ? 1 : 0;
				uint8_t * p = rgba + ((size_t)y * w + x) * 4;
				p[0] = r; p[1] = g; p[2] = b;
				p[3] = (uint8_t)(hit * 255 / 16);
			}
		}
	}

	static inline void RenderFolder(uint8_t * rgba, int w, int h)
	{
		Render(rgba, w, h, 229, 185, 74, [=](float x, float y) { return InFolder(x, y, (float)w, (float)h); });
	}

	//!A gray plate with a white arrow on it
	static inline void RenderUpArrow(uint8_t * rgba, int w, int h)
	{
		Render(rgba, w, h, 110, 118, 128, [=](float x, float y) { return InPlate(x, y, (float)w, (float)h); });
		for(int y = 0; y < h; y++)
		{
			for(int x = 0; x < w; x++)
			{
				int hit = 0;
				for(int sy = 0; sy < 4; sy++)
					for(int sx = 0; sx < 4; sx++)
						hit += InUpArrow(x + (sx + 0.5f) / 4.0f, y + (sy + 0.5f) / 4.0f, (float)w, (float)h) ? 1 : 0;
				if(hit)
				{
					uint8_t * p = rgba + ((size_t)y * w + x) * 4;
					p[0] = (uint8_t)((p[0] * (16 - hit) + 255 * hit) / 16);
					p[1] = (uint8_t)((p[1] * (16 - hit) + 255 * hit) / 16);
					p[2] = (uint8_t)((p[2] * (16 - hit) + 255 * hit) / 16);
				}
			}
		}
	}
}
