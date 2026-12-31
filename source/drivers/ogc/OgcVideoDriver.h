/****************************************************************************
 * Platform Abstraction Layer (OGC driver)
 * Daryl Borth 2026
 * OgcVideoDriver.h
 ***************************************************************************/
#pragma once

#include "../../coverflow/CoverFlowConfig.h"

#include <gccore.h>
#include "OgcEmulatorVideo.h"
#include "../VideoDriver.h"

//!GC/Wii VideoDriver: raw GX, double-buffered XFB.
//!\ingroup grp_ogc
class OgcVideoDriver : public VideoDriver
{
	public:
		OgcVideoDriver();
		~OgcVideoDriver() override;

		void init(int canvasHeight, DisplayAspect aspect) override;
		void shutdown() override;
		void renderMenu() override;
		void startMenuVideo() override;
		void clearScreen(const PixelColor& color) override;

		int getScreenWidth() const override { return screenWidth; }
		int getScreenHeight() const override { return screenHeight; }
		int getRefreshRate() const override { return vmode_60hz ? 60 : 50; }
		float getDeltaTime() const override { return vmode_60hz ? (1.0f / 60.0f) : (1.0f / 50.0f); }
		uint32_t getFrameTimer() override;
		void setFrameTimer(uint32_t frameTimer) override;
		void limitFrameTimer(uint32_t maxTicks) override;
		void consumeFrameTick() override;

		ImageRenderer* getImageRenderer() override { return imageRenderer; }
		GlyphRenderer* getGlyphRenderer() override { return glyphRenderer; }
		OgcEmulatorVideo* getEmulatorVideo() override { return emulatorVideo; }

		GXRModeObj* getVideoMode() const { return videoMode; };
		GXRModeObj* findVideoMode();
		GXRModeObj* findMenuMode();
		void setTiming(const GXRModeObj * mode);
		void fitToTv(GXRModeObj * mode);
		void setupVideoMode(GXRModeObj* mode);
		void waitForBufferReady();
		void presentBuffer();

	private:
		int screenWidth = 0;
		float tvAspect = 4.0f / 3.0f; // shape of the TV, fixed at init()
		int screenHeight = 0;
		GXRModeObj *videoMode = nullptr; // Current video mode
		bool vmode_60hz = true;

		ImageRenderer* imageRenderer = nullptr;
		GlyphRenderer* glyphRenderer = nullptr;
		OgcEmulatorVideo* emulatorVideo = nullptr;
};

//!GX-backed ImageRenderer for GuiImage/GuiImageData textures.
//!\ingroup grp_ogc
class OgcImageRenderer : public ImageRenderer
{
	public:
		void * createTexture(int width, int height) override;
		void loadTextureData(void * texture, const uint8_t * rgba, int width, int height) override;
		void fillTexture(void * texture, int width, int height, PixelSourceFn source, void * userdata) override;
		void destroyTexture(void * texture) override;
		void drawTexture(void * texture, float xpos, float ypos, uint16_t width, uint16_t height, float degrees, float scaleX, float scaleY, uint8_t alpha) override;
		void drawRectangle(float x, float y, float width, float height, PixelColor color) override;
		void drawMesh(const MeshVertex* vertices, size_t count) override;
		void* createMesh(const MeshVertex* vertices, size_t count) override;
		void destroyMesh(void* mesh) override;
		void drawMeshInstance(void* mesh, float x, float y, float scaleX, float scaleY) override;
		void drawTextureQuad(void * texture, uint16_t width, uint16_t height, const float corners[8], const float uvs[8], uint8_t alpha) override;
		bool supportsTexturePool(TextureFormat format) const override { return format == TextureFormat::RGB565; }
		size_t textureBytes(int width, int height, TextureFormat format) const override;
		void setTexturePool(TexturePool * newPool) override { pool = newPool; }
		void * createTextureInPool(TexturePool & fromPool, int width, int height) override;
	private:
		//!The GX format a texture of this renderer is stored in: RGB565 inside the pool, RGBA8 otherwise
		u8 gxFormatOf(void * texture) const;
		TexturePool * pool = nullptr;	//!< textures inside it are RGB565, everything else RGBA8
};

//!Frees the display lists destroyMesh() set aside. A list can still be waiting in the GX
//!FIFO when its owner lets go of it, so this runs only once the GPU is known to be idle (just
//!after GX_DrawDone()).
void OgcFreeRetiredMeshes();

//!GX-backed GlyphRenderer for GuiTextRenderer. Tracks its own GX vertex
//!format index (see setVertexFormat()) so it can be reused across draws.
//!\ingroup grp_ogc
class OgcGlyphRenderer : public GlyphRenderer {
	private:
		uint8_t vertexIndex;
		bool inText;			//!< between beginText() and endText(): the glyph state is already set
		bool textureCacheStale;	//!< glyph texture memory has changed since the texture cache was last invalidated

	public:
		//!\param vtxFmtIndex GX vertex format slot this renderer's draws use
		OgcGlyphRenderer(uint8_t vtxFmtIndex = GX_VTXFMT1);
		~OgcGlyphRenderer() override;

		void* createTexture(uint16_t width, uint16_t height) override;
		void loadTextureData(void* texture, FT_Bitmap* bitmap) override;
		void destroyTexture(void* texture) override;

		void beginText() override;
		void endText() override;
		void drawQuad(void* texture, int16_t screenX, int16_t screenY, uint16_t width, uint16_t height, const PixelColor& color) override;
		void drawQuadF(void* texture, float x, float y, float width, float height, const PixelColor& color) override;
		void drawFeature(int16_t screenX, int16_t screenY, uint16_t width, uint16_t height, const PixelColor& color) override;

		//!Changes which GX vertex format slot subsequent draws use.
		void setVertexFormat(uint8_t vtxFmtIndex);
};
