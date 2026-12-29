/****************************************************************************
 * Platform Abstraction Layer
 * Daryl Borth 2026
 * VideoDriver.h
 *
 * Platform video backend GuiImage and GuiText delegates to. Exactly one driver
 * implements this and assigns the single global instance below
 ***************************************************************************/
#pragma once

#include <cmath>
#include <stdint.h>
#include <stddef.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include "Mesh.h"
#include "TexturePool.h"
#include "ViewTransform.h"

// PixelColor and MeshVertex live in Mesh.h so host builds can use them without FreeType

class ImageRenderer;
class GlyphRenderer;
class EmulatorVideoDriver;

//!Platform video backend owning the frame lifecycle (init/render/clear,
//!screen size, refresh rate, delta time) and handing out an ImageRenderer
//!and a GlyphRenderer. GuiImage/GuiText never touch a platform texture
//!type directly, only these two renderers.
//!\ingroup grp_pal
class VideoDriver
{
	public:
		virtual ~VideoDriver() = default;

		//!\param canvasHeight Design canvas height. The width follows the screen's shape
		//!(see ViewTransform::CanvasWidth() and getScreenWidth())
		//!\param aspect The shape of the screen, or Auto to ask the system
		virtual void init(int canvasHeight, DisplayAspect aspect = DisplayAspect::Auto) = 0;
		//!Releases the video backend. Call after every other user of the renderers has finished.
		virtual void shutdown() = 0;

		virtual void startMenuVideo() = 0;

		//! Flushes the current frame to the screen and swaps buffers
		virtual void renderMenu() = 0;

		//! Clears the current frame buffer
		virtual void clearScreen(const PixelColor& color) = 0;

		//!\return the design canvas width: 640 on 4:3, 856 on 16:9. Units are square on screen
		virtual int getScreenWidth() const = 0;
		//!\return the design canvas height (as passed to init()): 480
		virtual int getScreenHeight() const = 0;
		//!\return the number of frames rendered so far (incremented once per render())
		virtual uint32_t getFrameTimer() = 0;
		virtual void setFrameTimer(uint32_t frameTimer) = 0;
		//! Caps the pending tick count at maxTicks. Safe against the tick source
		//! running concurrently (VI retrace / OSAlarm)
		virtual void limitFrameTimer(uint32_t maxTicks) = 0;
		//! Consumes one pending tick if there is one. Same concurrency guarantee.
		virtual void consumeFrameTick() = 0;
		//!\return the display refresh rate in Hz (50 for PAL/576i output, otherwise 60)
		virtual int getRefreshRate() const = 0;
		//!\return the nominal frame period in seconds (1/getRefreshRate()); not a measured time
		virtual float getDeltaTime() const = 0;

		//!\return where the canvas sits on the main render target
		const ViewTransform& getView() const { return view; }
		//!The UI reaches getOutputCount() outputs, each with its own pixel grid: the Wii U's TV and
		//!GamePad, one everywhere else. Something that has to land on whole pixels draws itself once per
		//!output, between setDrawOutput(i) and setDrawOutput(ALL_OUTPUTS), placed by getOutputView(i).
		static const int ALL_OUTPUTS = -1;
		virtual int getOutputCount() const { return 1; }
		//!\return where the canvas sits on that output
		virtual const ViewTransform& getOutputView(int output) const { (void)output; return view; }
		//!Sends the UI draws that follow to one output only, or back to all of them
		virtual void setDrawOutput(int output) { (void)output; }

		//!\return target pixels per design unit that text should be rasterized at, horizontally.
		//!Differs from getTextScaleY() where pixels are not square (Wii/GameCube on 16:9)
		float getTextScaleX() const { return textScaleX; }
		//!\return vertical counterpart of getTextScaleX()
		float getTextScaleY() const { return textScaleY; }
		//!\return the larger of the two, for sizing things by their finest detail (eg. edge feathering)
		float getUIScale() const { return textScaleX > textScaleY ? textScaleX : textScaleY; }

		//!\return the renderer GuiImage/GuiImageData draw through
		virtual ImageRenderer* getImageRenderer() = 0;
		//!\return the renderer GuiTextRenderer draws glyphs through
		virtual GlyphRenderer* getGlyphRenderer() = 0;
		virtual EmulatorVideoDriver* getEmulatorVideo() = 0;

	protected:
		//!Takes a canvas placement as the main one. Drivers with more than one target
		//!then raise the text scales to their sharpest
		void setView(const ViewTransform& transform)
		{
			view = transform;
			textScaleX = transform.scaleX;
			textScaleY = transform.scaleY;
		}

		ViewTransform view;
		float textScaleX = 1.0f;
		float textScaleY = 1.0f;
};

//!Platform image/texture backend GuiImageData and GuiImage delegate to.
//!Exactly one driver implements this and assigns the single
//!global instance below. GuiImageData/GuiImage never touch any platform
//!texture type directly, only imageSystem.
//!\ingroup grp_pal
class ImageRenderer
{
	public:
		virtual ~ImageRenderer() = default;
		//! Allocates an empty hardware-aligned texture buffer
		virtual void * createTexture(int width, int height) = 0;
		//! Loads raw RGBA8 pixels into the pre-allocated texture
		virtual void loadTextureData(void * texture, const uint8_t * rgba, int width, int height) = 0;
		//! Callback used by fillTexture(): supplies the RGBA8 color for pixel (x,y).
		typedef void (*PixelSourceFn)(int x, int y, PixelColor * outColor, void * userdata);
		//! Fills a texture created by createTexture() by invoking `source` once per destination
		//! pixel and writing the returned color directly into the texture's native memory layout
		//! (eg. GX's 4x4-tiled RGBA8). Lets platform-agnostic code synthesize or composite a
		//! full-size texture (blur/overlay/procedural effects, etc.) without ever needing to
		//! allocate a plain row-major RGBA8 buffer the size of the destination - callers only
		//! need scratch space for whatever smaller working set their pixel math requires.
		virtual void fillTexture(void * texture, int width, int height, PixelSourceFn source, void * userdata) = 0;
		//!Whether a texture allocated for allocWidth x allocHeight can be reloaded in place
		virtual bool canReuseTexture(int allocWidth, int allocHeight, int width, int height) const
		{
			return width <= allocWidth && height <= allocHeight;
		}
		//!---- Optional: textures stored in a TexturePool (see TexturePool.h) ----
		//!Whether textures of this format can live in a pool on this platform. The defaults say no,
		//!and callers then use plain createTexture() textures.
		virtual bool supportsTexturePool(TextureFormat format) const { (void)format; return false; }
		//!Bytes one texture of this size takes in the given format (padding included); 0 if unsupported
		virtual size_t textureBytes(int width, int height, TextureFormat format) const { (void)width; (void)height; (void)format; return 0; }
		//!Makes pool the pool this renderer recognises: drawTexture() uses its format for textures it
		//!owns, loadTextureData() converts into it, destroyTexture() hands slots back. nullptr detaches.
		//!Detach before the pool is destroyed.
		virtual void setTexturePool(TexturePool * pool) { (void)pool; }
		//!Takes a slot from pool for a texture of this size, or nullptr (pool full, or too big for a slot)
		virtual void * createTextureInPool(TexturePool & pool, int width, int height) { (void)pool; (void)width; (void)height; return nullptr; }
		//!Draws a texture on any four-cornered shape, for panels seen at an angle (the Cover Flow). Every platform provides it.
		//!\param corners x, y of the top left, top right, bottom right and bottom left corner, in design pixels
		//!\param uvs the texture coordinates (0..1) of those four corners, same order: a part of the texture, or
		//!reversed to flip it
		//!\param width,height the texture's size, as for drawTexture()
		virtual void drawTextureQuad(void * texture, uint16_t width, uint16_t height, const float corners[8], const float uvs[8], uint8_t alpha) { (void)texture; (void)width; (void)height; (void)corners; (void)uvs; (void)alpha; }
		//!Destroys a texture created by createTexture.
		virtual void destroyTexture(void * texture) = 0;
		//!Draws a texture created by createTexture.
		virtual void drawTexture(void * texture, float xpos, float ypos, uint16_t width, uint16_t height, float degrees, float scaleX, float scaleY, uint8_t alpha) = 0;
		//!Draws a solid-color rectangle (alpha-blended using color.a).
		virtual void drawRectangle(float x, float y, float width, float height, PixelColor color) = 0;
		//!Draws a triangle list: three vertices per triangle, each with its own color.
		//!Positions are in design-canvas pixels (the same space as drawRectangle()), colors are
		//!straight (non-premultiplied) RGBA blended source-over, so per-vertex alpha gives
		//!gradients and soft edges (see GuiMesh). Winding does not matter. A count that is not a
		//!multiple of 3 is rounded down.
		//!The vertices are copied (or consumed) before this returns, so the caller can free or
		//!reuse the array immediately.
		//!\param vertices Triangle list
		//!\param count Number of vertices
		virtual void drawMesh(const MeshVertex* vertices, size_t count) = 0;

		//!Hands a triangle list to the backend to keep in its own ready-to-draw form (a GX
		//!display list, a GX2 vertex buffer), so drawing it again with drawMeshInstance() costs
		//!the CPU almost nothing, where drawMesh() sends every vertex every time. Same vertex
		//!rules as drawMesh(); the vertices are copied. Call while drawing, since a backend may
		//!record from its current render state.
		//!\return An opaque handle for drawMeshInstance() and destroyMesh(), or nullptr if the
		//!backend can't, in which case the caller keeps using drawMesh()
		virtual void* createMesh(const MeshVertex* vertices, size_t count) { (void)vertices; (void)count; return nullptr; }
		//!Releases a mesh from createMesh(). Safe to call while draws that use it are still
		//!waiting to be submitted; the backend keeps it until they are done.
		virtual void destroyMesh(void* mesh) { (void)mesh; }
		//!Draws a mesh from createMesh() fully opaque, as its vertex colors say. Mesh vertex
		//!(vx, vy) lands at (x + vx * scaleX, y + vy * scaleY) in design-canvas pixels.
		//!\param mesh Handle from createMesh()
		//!\param x Where mesh (0,0) lands
		//!\param y Where mesh (0,0) lands
		//!\param scaleX Horizontal stretch about (x,y)
		//!\param scaleY Vertical stretch about (x,y)
		virtual void drawMeshInstance(void* mesh, float x, float y, float scaleX, float scaleY) { (void)mesh; (void)x; (void)y; (void)scaleX; (void)scaleY; }
};

//!Draws glyph textures and solid rectangles on behalf of GuiTextRenderer. Implemented per platform.
//!\ingroup grp_pal
class GlyphRenderer {
	public:
		virtual ~GlyphRenderer() = default;

		//!Allocates an empty single-channel glyph texture. Returns an opaque handle.
		virtual void* createTexture(uint16_t width, uint16_t height) = 0;
		//!Uploads a rasterized FreeType glyph bitmap into a texture from createTexture().
		virtual void loadTextureData(void* texture, FT_Bitmap* bitmap) = 0;
		//!Destroys a texture created by createTexture().
		virtual void destroyTexture(void* texture) = 0;

		//! Bracket the drawQuad() calls for the glyphs of one string, so a renderer whose draws need state
		//! set up (a texture shader, a blend mode) can set it once for the string rather than for every
		//! glyph.
		virtual void beginText() {}
		virtual void endText() {}

		virtual void drawQuad(void* texture, int16_t screenX, int16_t screenY, uint16_t width, uint16_t height, const PixelColor& color) = 0;
		//! drawQuad() at a position and size in fractional design pixels. A renderer that can place a quad between design pixels overrides
		//! this; the default rounds to whole design pixels and calls drawQuad().
		virtual void drawQuadF(void* texture, float x, float y, float width, float height, const PixelColor& color) {
			const long w = std::lround(width), h = std::lround(height);
			drawQuad(texture, (int16_t)std::lround(x), (int16_t)std::lround(y), (uint16_t)(w < 0 ? 0 : w), (uint16_t)(h < 0 ? 0 : h), color);
		}
		virtual void drawFeature(int16_t screenX, int16_t screenY, uint16_t width, uint16_t height, const PixelColor& color) = 0;
};
