/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxVideoDriver.h
 ***************************************************************************/
#pragma once
// No libnx here: the emulator core's own u8..u64 typedefs clash with libnx's, and NxEmulatorVideo includes this
#include <deko3d.hpp>
#include "../VideoDriver.h"
#include "../Mutex.h"
#include "NxGpuHeap.h"

//!A texture owned by NxImageRenderer or NxGlyphRenderer.
//!\ingroup grp_nx
struct NxTexture
{
	dk::Image image;
	NxHeapBlock block;       //!<memory the image lives in
	uint32_t descriptor;     //!<slot in the image descriptor table
	int width;
	int height;
	bool glyph;              //!<single channel (R8) glyph coverage rather than RGBA
};

//!A triangle list kept in GPU-readable memory between frames (ImageRenderer::createMesh()).
//!Vertices are stored as for any draw, positioned in NDC for an instance at the canvas origin
//!at scale 1, so drawing one only needs an offset and a scale.
//!\ingroup grp_nx
struct NxMesh
{
	NxHeapBlock block;
	uint32_t count;
};

//!One interleaved vertex of every UI draw: 20 bytes.
//!\ingroup grp_nx
struct NxVertex
{
	float x, y;          //!<NDC position
	float u, v;          //!<texture coordinate
	uint8_t r, g, b, a;  //!<straight RGBA color
};

class NxEmulatorVideo;

//!Switch VideoDriver: deko3d. The swapchain is 1920x1080. The UI is always rendered at that size,
//!which the system scales to the panel in handheld mode. Game frames are rendered at the size of
//!the screen (useTargetResolution()): the panel's 1280x720 in handheld, so filters and scanlines
//!work on real screen pixels. The design canvas is placed on either by a viewport.
//!
//!Draws are recorded straight into the frame's command buffer, with their vertices written to a
//!per-frame arena. Two frames are in flight: render() submits one and, at the start of the next,
//!waits for the frame before it to retire. Anything freed while a frame may still use it
//!(textures, meshes) is held back until that frame has retired.
//!\ingroup grp_nx
class NxVideoDriver : public VideoDriver
{
	public:
		NxVideoDriver();
		~NxVideoDriver() override;
		void init(int canvasHeight, DisplayAspect aspect) override;
		void shutdown() override;
		void startMenuVideo() override;
		void renderMenu() override;
		void clearScreen(const PixelColor& color) override;
		int getScreenWidth() const override { return screenWidth; }
		int getScreenHeight() const override { return screenHeight; }
		uint32_t getFrameTimer() override;
		void setFrameTimer(uint32_t frameTimer) override;
		void limitFrameTimer(uint32_t maxTicks) override;
		void consumeFrameTick() override;
		int getRefreshRate() const override { return 60; }
		float getDeltaTime() const override { return 1.0f / 60.0f; }
		ImageRenderer* getImageRenderer() override { return imageRenderer; }
		GlyphRenderer* getGlyphRenderer() override { return glyphRenderer; }
		EmulatorVideoDriver* getEmulatorVideo() override;

		//!Size of the swapchain images, which the UI fills
		static const int kTargetWidth = 1920;
		static const int kTargetHeight = 1080;
		//!Size of the handheld panel, which game frames are rendered at when undocked
		static const int kHandheldWidth = 1280;
		static const int kHandheldHeight = 720;

		//!The emulator core draws its own frames: it records into the frame that is ready, then ends it
		//!(present, and prepare the next).
		void endFrame();
		//!Size game frames are rendered at, in pixels. Follows docking, from the next frame on
		int getTargetWidth() const { return targetWidth; }
		int getTargetHeight() const { return targetHeight; }
		//!Where the canvas sits at that size. getView() is the UI's, on the whole swapchain image
		const ViewTransform& getTargetView() const { return targetView; }
		//!Renders the rest of this frame at getTargetWidth() x getTargetHeight(), in the top left of
		//!the swapchain image, and has only that part shown. Call before anything is drawn
		void useTargetResolution();

		//!False while the OS has taken the foreground away (HOME menu, sleep): nothing is drawn or presented then
		bool isForeground() const;

		//!\name Used by the renderers
		//!@{
		enum class Pipeline { None, Color, Texture, Glyph, OutputFilter, ScaleFX0, ScaleFX1, ScaleFX2, ScaleFX3, ScaleFX4 };

		//!Draws a quad whose four corners are given in design-canvas pixels, clockwise from the top left
		//!\param texture nullptr for a flat color
		//!\param uvs the texture coordinates of the four corners, same order (nullptr: the whole texture)
		//!\param linear sample with bilinear filtering, otherwise nearest
		void drawQuad(Pipeline pipeline, const NxTexture* texture, const float corners[8], PixelColor color, const float* uvs = nullptr, bool linear = true);
		//!drawQuad() through the output filter shader: sharp bilinear and/or scanlines
		//!\\param outWidth, outHeight size of the quad in target pixels
		//!\\param sharp sharp bilinear sampling (linear is then required)
		//!\\param scanlineStrength 0 turns scanlines off
		//!\\param sourceLines emulated lines covered by the quad
		void drawFiltered(const NxTexture* texture, const float corners[8], bool linear, float outWidth, float outHeight, bool sharp, float scanlineStrength, float sourceLines);
		//!Draws a ScaleFX pass over the whole of an offscreen target, sampling input0 and input1
		//!(nearest). Call endPasses() after the last one, before drawing to the screen again.
		void runPass(Pipeline pipeline, const NxTexture* target, const NxTexture* input0, const NxTexture* input1 = nullptr);
		void endPasses();
		//!A texture that runPass() can draw into. Freed with retireTexture()
		NxTexture* createRenderTarget(int width, int height, DkImageFormat format);
		//!Draws a triangle list given in design-canvas pixels, copied to this frame's arena
		void drawMesh(const MeshVertex* vertices, size_t count);
		//!Draws a retained mesh placed at (x, y) with the given stretch, in design-canvas pixels
		void drawMeshInstance(const NxMesh* mesh, float x, float y, float scaleX, float scaleY);

		NxTexture* createTexture(int width, int height, bool glyph);
		//!Queues pixels (RGBA8 or R8 rows, srcStride bytes apart) for upload into a texture
		void uploadTexture(NxTexture* texture, const uint8_t* pixels, int width, int height, int srcStride);
		//!Fills the top left width x height of a texture directly into the upload memory: fill() writes
		//!width * height pixels, tightly packed, to dst
		typedef void (*FillFn)(uint8_t * dst, void * context);
		void uploadTextureFilled(NxTexture* texture, int width, int height, FillFn fill, void * context);
		void retireTexture(NxTexture* texture);

		NxMesh* createMesh(const MeshVertex* vertices, size_t count);
		void retireMesh(NxMesh* mesh);
		//!@}

	private:
		static const int kFrames = 2;               //!<frames in flight
		static const int kSwapchainImages = 3;
		static const uint32_t kCmdBytes = 4 * 1024 * 1024;
		static const uint32_t kVertexBytes = 4 * 1024 * 1024;
		static const uint32_t kStagingBytes = 8 * 1024 * 1024;
		static const uint32_t kMaxDraws = 16384;    //!<keeps a frame inside kCmdBytes
		static const uint32_t kMaxTextures = 4096;

		struct Frame
		{
			dk::UniqueMemBlock cmdMem;
			dk::UniqueMemBlock vertexMem;
			dk::UniqueMemBlock stagingMem;
			dk::Fence fence;
			bool submitted = false;
			uint64_t serial = 0;   //!<which submitted frame this slot last held
		};

		struct Retired
		{
			NxTexture* texture;
			NxMesh* mesh;
			uint64_t serial;       //!<the frame that was being recorded when it was let go of
			Retired* next;
		};

		NxTexture* createImage(int width, int height, DkImageFormat format, uint32_t flags);
		void bindScreen();
		void updateTargetSize();
		void createShaders();
		void createSwapchain();
		void prepareFrame();
		void presentFrame();
		void releaseRetired(uint64_t completedSerial);
		void retire(NxTexture* texture, NxMesh* mesh);
		void useShader(Pipeline pipeline);
		void bindTexture(const NxTexture* texture, bool linear);
		void setPlacement(float offsetX, float offsetY, float scaleX, float scaleY);
		void flushUploads();
		NxVertex* allocVertices(uint32_t count, uint32_t& first);

		int screenWidth = 0;
		int screenHeight = 0;
		PixelColor clearColor = { 0, 0, 0, 255 };

		int targetWidth = kTargetWidth;    //!<size game frames are rendered at
		int targetHeight = kTargetHeight;
		ViewTransform targetView;
		int renderWidth = kTargetWidth;    //!<part of the swapchain image the frame being recorded uses
		int renderHeight = kTargetHeight;
		ViewTransform renderView;
		uint64_t startTick = 0;
		// getFrameTimer() is the frames the clock has counted less this offset, so the counter can be set,
		// capped and consumed without a thread ticking it. Atomic: the emulation thread and the UI read it.
		int64_t frameTimerOffset = 0;
		int64_t clockFrames() const;

		EmulatorVideoDriver* emulatorVideo = nullptr;
		ImageRenderer* imageRenderer = nullptr;
		GlyphRenderer* glyphRenderer = nullptr;

		dk::UniqueDevice device;
		dk::UniqueQueue queue;
		dk::UniqueCmdBuf cmdbuf;
		dk::UniqueSwapchain swapchain;

		dk::UniqueMemBlock framebufferMem;
		dk::Image framebuffers[kSwapchainImages];
		dk::UniqueMemBlock codeMem;
		dk::Shader vertexShader, colorShader, textureShader, glyphShader;
		dk::Shader outputFilterShader, scaleFxShaders[5];
		dk::UniqueMemBlock descriptorMem;      //!<image descriptor table, then the sampler descriptor, then the placement and filter uniforms
		uint32_t samplerOffset = 0;
		uint32_t uniformOffset = 0;
		uint32_t filterOffset = 0;

		NxGpuHeap imageHeap;
		NxGpuHeap meshHeap;
		uint16_t freeDescriptors[kMaxTextures];
		uint32_t freeDescriptorCount = 0;
		Mutex retireLock;
		Retired* retired = nullptr;

		Frame frames[kFrames];
		int frame = 0;            //!<slot being recorded
		int imageSlot = 0;        //!<swapchain image being rendered
		bool recording = false;
		uint64_t frameSerial = 0; //!<number of the frame being recorded
		uint32_t vertexUsed = 0;
		uint32_t stagingUsed = 0;
		uint32_t drawCount = 0;
		bool uploadBarrierPending = false;
		bool descriptorsDirty = true;
		Pipeline boundPipeline = Pipeline::None;
		const NxTexture* boundTexture = nullptr;
		bool boundLinear = true;
		bool boundMeshBuffer = false;
		bool placementIdentity = false;
		NxMesh* meshBound = nullptr;
};

//!deko3d ImageRenderer for GuiImage/GuiImageData.
//!\ingroup grp_nx
class NxImageRenderer : public ImageRenderer
{
	public:
		NxImageRenderer(NxVideoDriver * driver);
		void * createTexture(int width, int height) override;
		void loadTextureData(void * texture, const uint8_t * rgba, int width, int height) override;
		bool canReuseTexture(int allocWidth, int allocHeight, int width, int height) const override;
		void destroyTexture(void * texture) override;
		void drawTexture(void * texture, float xpos, float ypos, uint16_t width, uint16_t height, float degrees, float scaleX, float scaleY, uint8_t alpha) override;
		void drawRectangle(float x, float y, float width, float height, PixelColor color) override;
		void fillTexture(void * texture, int width, int height, PixelSourceFn source, void * userdata) override;
		void drawTextureQuad(void * texture, uint16_t width, uint16_t height, const float corners[8], const float uvs[8], uint8_t alpha) override;
		void drawMesh(const MeshVertex* vertices, size_t count) override;
		void* createMesh(const MeshVertex* vertices, size_t count) override;
		void destroyMesh(void* mesh) override;
		void drawMeshInstance(void* mesh, float x, float y, float scaleX, float scaleY) override;
	private:
		NxVideoDriver * driver;
};

//!deko3d GlyphRenderer for GuiTextRenderer.
//!\ingroup grp_nx
class NxGlyphRenderer : public GlyphRenderer
{
	public:
		NxGlyphRenderer(NxVideoDriver * driver);
		void* createTexture(uint16_t width, uint16_t height) override;
		void loadTextureData(void* texture, FT_Bitmap* bitmap) override;
		void destroyTexture(void* texture) override;
		void drawQuad(void* texture, int16_t screenX, int16_t screenY, uint16_t width, uint16_t height, const PixelColor& color) override;
		void drawQuadF(void* texture, float x, float y, float width, float height, const PixelColor& color) override;
		void drawFeature(int16_t screenX, int16_t screenY, uint16_t width, uint16_t height, const PixelColor& color) override;
	private:
		NxVideoDriver * driver;
};
