/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxVideoDriver.cpp
 ***************************************************************************/
#include "NxSwitch.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <new>

#include "../Platform.h"
#include "NxVideoDriver.h"
#include "NxPlatform.h"
#include "NxEmulatorVideo.h"

#include "ui_vsh_dksh.h"
#include "ui_color_fsh_dksh.h"
#include "ui_texture_fsh_dksh.h"
#include "ui_glyph_fsh_dksh.h"
#include "outputfilter_fsh_dksh.h"
#include "scalefx_pass0_fsh_dksh.h"
#include "scalefx_pass1_fsh_dksh.h"
#include "scalefx_pass2_fsh_dksh.h"
#include "scalefx_pass3_fsh_dksh.h"
#include "scalefx_pass4_fsh_dksh.h"

namespace
{
	inline uint32_t AlignUp(uint32_t v, uint32_t a) { return (v + a - 1) & ~(a - 1); }

	inline float DegToRad(float degrees)
	{
		return degrees * (3.14159265358979323846f / 180.0f);
	}

	// Corners of a quad scaled and rotated about its own center, in design-canvas pixels, clockwise
	// from the top left. Rotating here keeps the rotation rigid whatever the canvas aspect.
	void QuadCorners(float x, float y, float w, float h, float scaleX, float scaleY, float degrees, float corners[8])
	{
		const float cx = x + w * 0.5f;
		const float cy = y + h * 0.5f;
		const float hw = w * scaleX * 0.5f;
		const float hh = h * scaleY * 0.5f;

		static const float lx[4] = { -1.0f, 1.0f, 1.0f, -1.0f };
		static const float ly[4] = { -1.0f, -1.0f, 1.0f, 1.0f }; // pixel space is y-down

		if(degrees == 0.0f)
		{
			for(int i = 0; i < 4; i++)
			{
				corners[i * 2 + 0] = cx + lx[i] * hw;
				corners[i * 2 + 1] = cy + ly[i] * hh;
			}
			return;
		}

		const float rad = DegToRad(degrees);
		const float c = cosf(rad);
		const float s = sinf(rad);
		for(int i = 0; i < 4; i++)
		{
			const float dx = lx[i] * hw;
			const float dy = ly[i] * hh;
			corners[i * 2 + 0] = cx + dx * c - dy * s;
			corners[i * 2 + 1] = cy + dx * s + dy * c;
		}
	}

	void RectCorners(float x, float y, float w, float h, float corners[8])
	{
		corners[0] = x;     corners[1] = y;
		corners[2] = x + w; corners[3] = y;
		corners[4] = x + w; corners[5] = y + h;
		corners[6] = x;     corners[7] = y + h;
	}
}

/****************************************************************************
 * NxVideoDriver
 ***************************************************************************/
NxVideoDriver::NxVideoDriver() {}

NxVideoDriver::~NxVideoDriver()
{
	shutdown();
}

bool NxVideoDriver::isForeground() const
{
	return platform->getStatus() == Status::Running;
}

void NxVideoDriver::init(int canvasHeight, DisplayAspect aspect)
{
	const float screenAspect = (float)kTargetWidth / kTargetHeight;
	screenWidth = ViewTransform::CanvasWidth(canvasHeight, ViewTransform::AspectOf(aspect, screenAspect));
	screenHeight = canvasHeight;
	setView(ViewTransform::Fit(screenWidth, canvasHeight, kTargetWidth, kTargetHeight, screenAspect));
	startTick = armGetSystemTick();

	device = dk::DeviceMaker{}.create();
	queue = dk::QueueMaker{device}.setFlags(DkQueueFlags_Graphics).create();
	cmdbuf = dk::CmdBufMaker{device}.create();

	imageHeap.init(device, DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image, 16 * 1024 * 1024);
	meshHeap.init(device, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached, 2 * 1024 * 1024);

	for(int i = 0; i < kFrames; i++)
	{
		const uint32_t flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
		frames[i].cmdMem = dk::MemBlockMaker{device, kCmdBytes}.setFlags(flags).create();
		frames[i].vertexMem = dk::MemBlockMaker{device, kVertexBytes}.setFlags(flags).create();
		frames[i].stagingMem = dk::MemBlockMaker{device, kStagingBytes}.setFlags(flags).create();
	}

	// Image descriptor table, then the two samplers (0 linear, 1 nearest; both clamped), then the placement and filter uniforms
	samplerOffset = AlignUp(kMaxTextures * sizeof(dk::ImageDescriptor), DK_SAMPLER_DESCRIPTOR_ALIGNMENT);
	uniformOffset = AlignUp(samplerOffset + 2 * sizeof(dk::SamplerDescriptor), DK_UNIFORM_BUF_ALIGNMENT);
	filterOffset = uniformOffset + DK_UNIFORM_BUF_ALIGNMENT;
	descriptorMem = dk::MemBlockMaker{device, AlignUp(filterOffset + DK_UNIFORM_BUF_ALIGNMENT, DK_MEMBLOCK_ALIGNMENT)}
		.setFlags(DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached).create();

	dk::SamplerDescriptor* samplers = reinterpret_cast<dk::SamplerDescriptor*>(static_cast<uint8_t*>(descriptorMem.getCpuAddr()) + samplerOffset);
	samplers[0].initialize(dk::Sampler{}
		.setFilter(DkFilter_Linear, DkFilter_Linear)
		.setWrapMode(DkWrapMode_ClampToEdge, DkWrapMode_ClampToEdge, DkWrapMode_ClampToEdge));
	samplers[1].initialize(dk::Sampler{}
		.setFilter(DkFilter_Nearest, DkFilter_Nearest)
		.setWrapMode(DkWrapMode_ClampToEdge, DkWrapMode_ClampToEdge, DkWrapMode_ClampToEdge));

	for(uint32_t i = 0; i < kMaxTextures; i++)
		freeDescriptors[i] = (uint16_t)(kMaxTextures - 1 - i);
	freeDescriptorCount = kMaxTextures;

	createShaders();
	createSwapchain();
	updateTargetSize();

	imageRenderer = new NxImageRenderer(this);
	glyphRenderer = new NxGlyphRenderer(this);
	emulatorVideo = new NxEmulatorVideo();
	emulatorVideo->init(this);

	prepareFrame();
}

void NxVideoDriver::createShaders()
{
	struct Blob { const uint8_t * data; uint32_t size; dk::Shader * shader; };
	Blob blobs[] =
	{
		{ ui_vsh_dksh,          ui_vsh_dksh_size,          &vertexShader },
		{ ui_color_fsh_dksh,    ui_color_fsh_dksh_size,    &colorShader },
		{ ui_texture_fsh_dksh,  ui_texture_fsh_dksh_size,  &textureShader },
		{ ui_glyph_fsh_dksh,    ui_glyph_fsh_dksh_size,    &glyphShader },
		{ outputfilter_fsh_dksh,   outputfilter_fsh_dksh_size,   &outputFilterShader },
		{ scalefx_pass0_fsh_dksh,  scalefx_pass0_fsh_dksh_size,  &scaleFxShaders[0] },
		{ scalefx_pass1_fsh_dksh,  scalefx_pass1_fsh_dksh_size,  &scaleFxShaders[1] },
		{ scalefx_pass2_fsh_dksh,  scalefx_pass2_fsh_dksh_size,  &scaleFxShaders[2] },
		{ scalefx_pass3_fsh_dksh,  scalefx_pass3_fsh_dksh_size,  &scaleFxShaders[3] },
		{ scalefx_pass4_fsh_dksh,  scalefx_pass4_fsh_dksh_size,  &scaleFxShaders[4] },
	};

	uint32_t total = 0;
	for(const Blob & b : blobs)
		total += AlignUp(b.size, DK_SHADER_CODE_ALIGNMENT);

	// A GPU hardware bug makes the end of a code block unusable for shaders, so leave it empty
	codeMem = dk::MemBlockMaker{device, AlignUp(total + DK_SHADER_CODE_UNUSABLE_SIZE, DK_MEMBLOCK_ALIGNMENT)}
		.setFlags(DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Code).create();

	uint32_t offset = 0;
	for(const Blob & b : blobs)
	{
		memcpy(static_cast<uint8_t*>(codeMem.getCpuAddr()) + offset, b.data, b.size);
		dk::ShaderMaker{codeMem, offset}.initialize(*b.shader);
		offset += AlignUp(b.size, DK_SHADER_CODE_ALIGNMENT);
	}
}

void NxVideoDriver::createSwapchain()
{
	nwindowSetDimensions(nwindowGetDefault(), kTargetWidth, kTargetHeight);

	dk::ImageLayout layout;
	dk::ImageLayoutMaker{device}
		.setFlags(DkImageFlags_UsageRender | DkImageFlags_UsagePresent | DkImageFlags_HwCompression)
		.setFormat(DkImageFormat_RGBA8_Unorm)
		.setDimensions(kTargetWidth, kTargetHeight)
		.initialize(layout);

	const uint32_t imageSize = AlignUp((uint32_t)layout.getSize(), layout.getAlignment());
	framebufferMem = dk::MemBlockMaker{device, AlignUp(kSwapchainImages * imageSize, DK_MEMBLOCK_ALIGNMENT)}
		.setFlags(DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image).create();

	std::array<DkImage const*, kSwapchainImages> images;
	for(int i = 0; i < kSwapchainImages; i++)
	{
		framebuffers[i].initialize(layout, framebufferMem, i * imageSize);
		images[i] = &framebuffers[i];
	}

	swapchain = dk::SwapchainMaker{device, nwindowGetDefault(), images}.create();
	swapchain.setSwapInterval(1);
}

void NxVideoDriver::shutdown()
{
	if(!device)
		return;

	queue.waitIdle();

	delete emulatorVideo;
	emulatorVideo = nullptr;
	delete imageRenderer;
	imageRenderer = nullptr;
	delete glyphRenderer;
	glyphRenderer = nullptr;

	releaseRetired(UINT64_MAX);

	imageHeap.shutdown();
	meshHeap.shutdown();

	swapchain = nullptr;
	cmdbuf = nullptr;
	for(int i = 0; i < kFrames; i++)
	{
		frames[i].cmdMem = nullptr;
		frames[i].vertexMem = nullptr;
		frames[i].stagingMem = nullptr;
	}
	framebufferMem = nullptr;
	codeMem = nullptr;
	descriptorMem = nullptr;
	queue = nullptr;
	device = nullptr;
}

// Frames elapsed on the system clock at 60000/1001 Hz. The system tick runs at armGetSystemTickFreq() (19.2 MHz)
int64_t NxVideoDriver::clockFrames() const
{
	// Frames elapsed at 60000/1001 Hz. The system tick runs at armGetSystemTickFreq() (19.2 MHz)
	const uint64_t elapsed = armGetSystemTick() - startTick;
	return (int64_t)((elapsed * 60000ULL) / ((uint64_t)armGetSystemTickFreq() * 1001ULL));
}

uint32_t NxVideoDriver::getFrameTimer()
{
	return (uint32_t)(clockFrames() - __atomic_load_n(&frameTimerOffset, __ATOMIC_RELAXED));
}

void NxVideoDriver::setFrameTimer(uint32_t frameTimer)
{
	__atomic_store_n(&frameTimerOffset, clockFrames() - (int64_t)frameTimer, __ATOMIC_RELAXED);
}

// Caps the pending ticks at maxTicks, safe against another thread consuming or setting at the same time
void NxVideoDriver::limitFrameTimer(uint32_t maxTicks)
{
	int64_t offset = __atomic_load_n(&frameTimerOffset, __ATOMIC_RELAXED);
	const int64_t capped = clockFrames() - (int64_t)maxTicks;

	// The offset only ever moves forward here: a larger offset is a smaller count
	while (offset < capped &&
		!__atomic_compare_exchange_n(&frameTimerOffset, &offset, capped, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED))
	{
	}
}

// Consumes one pending tick if there is one
void NxVideoDriver::consumeFrameTick()
{
	int64_t offset = __atomic_load_n(&frameTimerOffset, __ATOMIC_RELAXED);
	while (clockFrames() - offset > 0 &&
		!__atomic_compare_exchange_n(&frameTimerOffset, &offset, offset + 1, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED))
	{
	}
}

void NxVideoDriver::clearScreen(const PixelColor& color)
{
	clearColor = color;
}

/****************************************************************************
 * Frame lifecycle
 ***************************************************************************/
void NxVideoDriver::prepareFrame()
{
	recording = false;
	// Held for the whole frame, so placement and drawing agree
	updateTargetSize();
	if(!isForeground())
		return;

	Frame & f = frames[frame];

	// This slot last held the frame submitted kFrames ago: wait for it before reusing its memory
	if(f.submitted)
	{
		f.fence.wait();
		f.submitted = false;
		releaseRetired(f.serial);
	}

	frameSerial++;
	vertexUsed = stagingUsed = drawCount = 0;
	uploadBarrierPending = false;
	boundPipeline = Pipeline::None;
	boundTexture = nullptr;
	boundLinear = true;
	boundMeshBuffer = false;
	placementIdentity = false;

	cmdbuf.clear();
	cmdbuf.addMemory(f.cmdMem, 0, kCmdBytes);

	imageSlot = queue.acquireImage(swapchain);

	// Descriptors may have been rewritten since the last frame
	cmdbuf.barrier(DkBarrier_None, DkInvalidateFlags_Descriptors);
	cmdbuf.bindImageDescriptorSet(descriptorMem.getGpuAddr(), kMaxTextures);
	cmdbuf.bindSamplerDescriptorSet(descriptorMem.getGpuAddr() + samplerOffset, 2);
	cmdbuf.bindUniformBuffer(DkStage_Vertex, 0, descriptorMem.getGpuAddr() + uniformOffset, DK_UNIFORM_BUF_ALIGNMENT);
	cmdbuf.bindUniformBuffer(DkStage_Fragment, 0, descriptorMem.getGpuAddr() + filterOffset, DK_UNIFORM_BUF_ALIGNMENT);

	renderWidth = kTargetWidth;
	renderHeight = kTargetHeight;
	renderView = view;
	bindScreen();
	cmdbuf.clearColor(0, DkColorMask_RGBA, clearColor.r / 255.0f, clearColor.g / 255.0f, clearColor.b / 255.0f, clearColor.a / 255.0f);

	cmdbuf.bindRasterizerState(dk::RasterizerState{}.setCullMode(DkFace_None));
	cmdbuf.bindColorState(dk::ColorState{}.setBlendEnable(0, true));
	cmdbuf.bindColorWriteState(dk::ColorWriteState{});
	cmdbuf.bindDepthStencilState(dk::DepthStencilState{}.setDepthTestEnable(false).setDepthWriteEnable(false));
	cmdbuf.bindBlendStates(0, dk::BlendState{}
		.setOps(DkBlendOp_Add, DkBlendOp_Add)
		.setFactors(DkBlendFactor_SrcAlpha, DkBlendFactor_InvSrcAlpha, DkBlendFactor_SrcAlpha, DkBlendFactor_InvSrcAlpha));

	cmdbuf.bindVtxAttribState({
		DkVtxAttribState{ 0, 0, offsetof(NxVertex, x), DkVtxAttribSize_2x32, DkVtxAttribType_Float, 0 },
		DkVtxAttribState{ 0, 0, offsetof(NxVertex, u), DkVtxAttribSize_2x32, DkVtxAttribType_Float, 0 },
		DkVtxAttribState{ 0, 0, offsetof(NxVertex, r), DkVtxAttribSize_4x8,  DkVtxAttribType_Unorm, 0 },
	});
	cmdbuf.bindVtxBufferState({ DkVtxBufferState{ sizeof(NxVertex), 0 } });
	cmdbuf.bindVtxBuffer(0, f.vertexMem.getGpuAddr(), kVertexBytes);

	recording = true;
}

void NxVideoDriver::bindScreen()
{
	dk::ImageView colorTarget{ framebuffers[imageSlot] };
	cmdbuf.bindRenderTargets(&colorTarget);
	cmdbuf.setViewports(0, { { renderView.x, renderView.y, renderView.width, renderView.height, 0.0f, 1.0f } });
	cmdbuf.setScissors(0, { { 0, 0, (uint32_t)renderWidth, (uint32_t)renderHeight } });
}

void NxVideoDriver::updateTargetSize()
{
	const bool docked = static_cast<NxPlatform*>(platform)->isDocked();
	targetWidth = docked ? kTargetWidth : kHandheldWidth;
	targetHeight = docked ? kTargetHeight : kHandheldHeight;
	targetView = ViewTransform::Fit(screenWidth, screenHeight, targetWidth, targetHeight, (float)targetWidth / targetHeight);
}

void NxVideoDriver::useTargetResolution()
{
	if(!recording)
		return;

	renderWidth = targetWidth;
	renderHeight = targetHeight;
	renderView = targetView;
	bindScreen();
}

void NxVideoDriver::presentFrame()
{
	if(!recording)
	{
		// Out of the foreground nothing is drawn, so nothing paces the caller: don't let it spin
		svcSleepThread(16000000LL);
		return;
	}

	Frame & f = frames[frame];

	queue.submitCommands(cmdbuf.finishList());
	// Read when the image is queued: shows the part of it this frame rendered
	swapchain.setCrop(0, 0, renderWidth, renderHeight);
	queue.presentImage(swapchain, imageSlot);
	queue.signalFence(f.fence, true);

	f.submitted = true;
	f.serial = frameSerial;
	frame = (frame + 1) % kFrames;
	recording = false;
}

void NxVideoDriver::startMenuVideo()
{
}

void NxVideoDriver::renderMenu()
{
	endFrame();
}

void NxVideoDriver::endFrame()
{
	presentFrame();
	prepareFrame();
}

EmulatorVideoDriver* NxVideoDriver::getEmulatorVideo()
{
	return emulatorVideo;
}

/****************************************************************************
 * Draw state
 ***************************************************************************/
void NxVideoDriver::flushUploads()
{
	if(!uploadBarrierPending)
		return;

	// Uploads copied this frame must land before anything samples them
	cmdbuf.barrier(DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_L2Cache);
	uploadBarrierPending = false;
}

void NxVideoDriver::useShader(Pipeline pipeline)
{
	if(pipeline == boundPipeline)
		return;

	const dk::Shader * fragment = &colorShader;
	if(pipeline == Pipeline::Texture)
		fragment = &textureShader;
	else if(pipeline == Pipeline::Glyph)
		fragment = &glyphShader;
	else if(pipeline == Pipeline::OutputFilter)
		fragment = &outputFilterShader;
	else if(pipeline >= Pipeline::ScaleFX0)
		fragment = &scaleFxShaders[static_cast<int>(pipeline) - static_cast<int>(Pipeline::ScaleFX0)];

	cmdbuf.bindShaders(DkStageFlag_GraphicsMask, { &vertexShader, fragment });
	boundPipeline = pipeline;
}

void NxVideoDriver::bindTexture(const NxTexture * texture, bool linear)
{
	if(texture == boundTexture && linear == boundLinear)
		return;

	cmdbuf.bindTextures(DkStage_Fragment, 0, dkMakeTextureHandle(texture->descriptor, linear ? 0 : 1));
	boundTexture = texture;
	boundLinear = linear;
}

void NxVideoDriver::setPlacement(float offsetX, float offsetY, float scaleX, float scaleY)
{
	const float xf[4] = { offsetX, offsetY, scaleX, scaleY };
	cmdbuf.pushConstants(descriptorMem.getGpuAddr() + uniformOffset, DK_UNIFORM_BUF_ALIGNMENT, 0, sizeof(xf), xf);
}

NxVertex * NxVideoDriver::allocVertices(uint32_t count, uint32_t & first)
{
	if(drawCount >= kMaxDraws || vertexUsed + count > kVertexBytes / sizeof(NxVertex))
		return nullptr;

	first = vertexUsed;
	vertexUsed += count;
	drawCount++;
	return static_cast<NxVertex*>(frames[frame].vertexMem.getCpuAddr()) + first;
}

void NxVideoDriver::drawQuad(Pipeline pipeline, const NxTexture * texture, const float corners[8], PixelColor color, const float * uvs, bool linear)
{
	if(!recording)
		return;

	uint32_t first;
	NxVertex * v = allocVertices(6, first);
	if(!v)
		return;

	const float invW = 2.0f / screenWidth;
	const float invH = 2.0f / screenHeight;

	// TL TR BR BL, then two triangles: TL TR BR and TL BR BL
	static const float us[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
	static const float vs[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
	static const int order[6] = { 0, 1, 2, 0, 2, 3 };

	for(int i = 0; i < 6; i++)
	{
		const int c = order[i];
		v[i].x = corners[c * 2 + 0] * invW - 1.0f;
		v[i].y = corners[c * 2 + 1] * invH - 1.0f;
		v[i].u = uvs ? uvs[c * 2 + 0] : us[c];
		v[i].v = uvs ? uvs[c * 2 + 1] : vs[c];
		v[i].r = color.r; v[i].g = color.g; v[i].b = color.b; v[i].a = color.a;
	}

	flushUploads();
	useShader(pipeline);
	if(texture)
		bindTexture(texture, linear);

	if(boundMeshBuffer)
	{
		cmdbuf.bindVtxBuffer(0, frames[frame].vertexMem.getGpuAddr(), kVertexBytes);
		boundMeshBuffer = false;
	}
	if(!placementIdentity)
	{
		setPlacement(0.0f, 0.0f, 1.0f, 1.0f);
		placementIdentity = true;
	}

	cmdbuf.draw(DkPrimitive_Triangles, 6, 1, first, 0);
}

void NxVideoDriver::drawFiltered(const NxTexture * texture, const float corners[8], bool linear, float outWidth, float outHeight, bool sharp, float scanlineStrength, float sourceLines)
{
	if(!recording || !texture)
		return;

	// std140 layout of the Params block in outputfilter_fsh.glsl
	const float params[8] = { outWidth, outHeight, sharp ? 1.0f : 0.0f, 0.0f, scanlineStrength, sourceLines, 0.0f, 0.0f };
	cmdbuf.pushConstants(descriptorMem.getGpuAddr() + filterOffset, DK_UNIFORM_BUF_ALIGNMENT, 0, sizeof(params), params);
	drawQuad(Pipeline::OutputFilter, texture, corners, PixelColor{ 255, 255, 255, 255 }, nullptr, linear);
}

void NxVideoDriver::runPass(Pipeline pipeline, const NxTexture * target, const NxTexture * input0, const NxTexture * input1)
{
	if(!recording || !target || !input0)
		return;

	// The last frame may still be sampling the target, and the targets' descriptors may
	// have been written during this frame
	cmdbuf.barrier(DkBarrier_Fragments, DkInvalidateFlags_Image | DkInvalidateFlags_Descriptors);

	dk::ImageView colorTarget{ target->image };
	cmdbuf.bindRenderTargets(&colorTarget);
	cmdbuf.setViewports(0, { { 0.0f, 0.0f, (float)target->width, (float)target->height, 0.0f, 1.0f } });
	cmdbuf.setScissors(0, { { 0, 0, (uint32_t)target->width, (uint32_t)target->height } });
	// All four channels of a pass carry data
	cmdbuf.bindColorState(dk::ColorState{}.setBlendEnable(0, false));

	if(input1)
		cmdbuf.bindTextures(DkStage_Fragment, 1, dkMakeTextureHandle(input1->descriptor, 1));

	// The whole canvas is the whole viewport, so this covers the target
	float corners[8];
	RectCorners(0.0f, 0.0f, (float)screenWidth, (float)screenHeight, corners);
	drawQuad(pipeline, input0, corners, PixelColor{ 255, 255, 255, 255 }, nullptr, false);

	cmdbuf.barrier(DkBarrier_Fragments, DkInvalidateFlags_Image);
}

void NxVideoDriver::endPasses()
{
	if(!recording)
		return;

	bindScreen();
	cmdbuf.bindColorState(dk::ColorState{}.setBlendEnable(0, true));
}

void NxVideoDriver::drawMesh(const MeshVertex * vertices, size_t count)
{
	count -= count % 3;
	if(!recording || !vertices || count == 0)
		return;

	uint32_t first;
	NxVertex * v = allocVertices((uint32_t)count, first);
	if(!v)
		return;

	const float invW = 2.0f / screenWidth;
	const float invH = 2.0f / screenHeight;
	for(size_t i = 0; i < count; i++)
	{
		const MeshVertex & m = vertices[i];
		v[i].x = m.x * invW - 1.0f;
		v[i].y = m.y * invH - 1.0f;
		v[i].u = v[i].v = 0.0f;
		v[i].r = m.c.r; v[i].g = m.c.g; v[i].b = m.c.b; v[i].a = m.c.a;
	}

	flushUploads();
	useShader(Pipeline::Color);

	if(boundMeshBuffer)
	{
		cmdbuf.bindVtxBuffer(0, frames[frame].vertexMem.getGpuAddr(), kVertexBytes);
		boundMeshBuffer = false;
	}
	if(!placementIdentity)
	{
		setPlacement(0.0f, 0.0f, 1.0f, 1.0f);
		placementIdentity = true;
	}

	cmdbuf.draw(DkPrimitive_Triangles, (uint32_t)count, 1, first, 0);
}

void NxVideoDriver::drawMeshInstance(const NxMesh * mesh, float x, float y, float scaleX, float scaleY)
{
	if(!recording || !mesh || mesh->count == 0 || drawCount >= kMaxDraws)
		return;
	drawCount++;

	flushUploads();
	useShader(Pipeline::Color);

	cmdbuf.bindVtxBuffer(0, meshHeap.gpuAddr(mesh->block), mesh->block.size);
	boundMeshBuffer = true;

	setPlacement(x * (2.0f / screenWidth) - 1.0f, y * (2.0f / screenHeight) - 1.0f, scaleX, scaleY);
	placementIdentity = false;

	cmdbuf.draw(DkPrimitive_Triangles, mesh->count, 1, 0, 0);
}

/****************************************************************************
 * Textures and meshes
 ***************************************************************************/
NxTexture * NxVideoDriver::createTexture(int width, int height, bool glyph)
{
	NxTexture * texture = createImage(width, height, glyph ? DkImageFormat_R8_Unorm : DkImageFormat_RGBA8_Unorm, 0);
	if(texture)
		texture->glyph = glyph;
	return texture;
}

NxTexture * NxVideoDriver::createRenderTarget(int width, int height, DkImageFormat format)
{
	return createImage(width, height, format, DkImageFlags_UsageRender);
}

NxTexture * NxVideoDriver::createImage(int width, int height, DkImageFormat format, uint32_t flags)
{
	if(width <= 0) width = 1;
	if(height <= 0) height = 1;

	if(freeDescriptorCount == 0)
		return nullptr;

	dk::ImageLayout layout;
	dk::ImageLayoutMaker{device}
		.setFlags(flags)
		.setFormat(format)
		.setDimensions(width, height)
		.initialize(layout);

	NxTexture * texture = new (std::nothrow) NxTexture();
	if(!texture)
		return nullptr;

	if(!imageHeap.alloc((uint32_t)layout.getSize(), layout.getAlignment(), texture->block))
	{
		delete texture;
		return nullptr;
	}

	texture->image.initialize(layout, imageHeap.memBlock(texture->block), texture->block.offset);
	texture->descriptor = freeDescriptors[--freeDescriptorCount];
	texture->width = width;
	texture->height = height;
	texture->glyph = false;

	dk::ImageDescriptor * descriptors = static_cast<dk::ImageDescriptor*>(descriptorMem.getCpuAddr());
	descriptors[texture->descriptor].initialize(dk::ImageView{texture->image});

	return texture;
}

namespace
{
	struct RowCopy { const uint8_t * pixels; int srcStride; uint32_t rowBytes; int height; };

	void CopyRows(uint8_t * dst, void * context)
	{
		const RowCopy & c = *static_cast<RowCopy *>(context);
		for(int y = 0; y < c.height; y++)
			memcpy(dst + (size_t)y * c.rowBytes, c.pixels + (size_t)y * c.srcStride, c.rowBytes);
	}
}

void NxVideoDriver::uploadTexture(NxTexture * texture, const uint8_t * pixels, int width, int height, int srcStride)
{
	if(!texture || !pixels || width <= 0 || height <= 0)
		return;

	if(width > texture->width) width = texture->width;
	if(height > texture->height) height = texture->height;

	RowCopy copy = { pixels, srcStride, (uint32_t)width * (texture->glyph ? 1 : 4), height };
	uploadTextureFilled(texture, width, height, CopyRows, &copy);
}

void NxVideoDriver::uploadTextureFilled(NxTexture * texture, int width, int height, FillFn fill, void * context)
{
	if(!texture || !fill || width <= 0 || height <= 0)
		return;

	if(width > texture->width) width = texture->width;
	if(height > texture->height) height = texture->height;

	const uint32_t size = (uint32_t)width * (uint32_t)height * (texture->glyph ? 1 : 4);
	const DkImageRect rect = { 0, 0, 0, (uint32_t)width, (uint32_t)height, 1 };

	// Small uploads ride in the frame's own command buffer, written into its staging arena
	const uint32_t offset = AlignUp(stagingUsed, 64);
	if(recording && offset + size <= kStagingBytes)
	{
		fill(static_cast<uint8_t*>(frames[frame].stagingMem.getCpuAddr()) + offset, context);
		stagingUsed = offset + size;

		cmdbuf.copyBufferToImage(DkCopyBuf{ frames[frame].stagingMem.getGpuAddr() + offset, 0, 0 }, dk::ImageView{texture->image}, rect);
		uploadBarrierPending = true;
		return;
	}

	// Too big for the arena, or no frame is being recorded: copy now through a throwaway
	// buffer, and wait for it. Rare: it is a whole full-screen image or an upload while paused.
	dk::UniqueMemBlock staging = dk::MemBlockMaker{device, AlignUp(size, DK_MEMBLOCK_ALIGNMENT)}
		.setFlags(DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached).create();
	dk::UniqueMemBlock cmdMem = dk::MemBlockMaker{device, DK_MEMBLOCK_ALIGNMENT}
		.setFlags(DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached).create();
	if(!staging || !cmdMem)
		return;

	fill(static_cast<uint8_t*>(staging.getCpuAddr()), context);

	dk::UniqueCmdBuf copyBuf = dk::CmdBufMaker{device}.create();
	copyBuf.addMemory(cmdMem, 0, cmdMem.getSize());
	copyBuf.copyBufferToImage(DkCopyBuf{ staging.getGpuAddr(), 0, 0 }, dk::ImageView{texture->image}, rect);
	copyBuf.barrier(DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_L2Cache);
	queue.submitCommands(copyBuf.finishList());
	queue.waitIdle();
}

void NxVideoDriver::retire(NxTexture * texture, NxMesh * mesh)
{
	Retired * r = new (std::nothrow) Retired{ texture, mesh, frameSerial, nullptr };
	if(!r)
		return; // leaks the texture rather than freeing something a frame may still read

	MutexLock guard(retireLock);
	r->next = retired;
	retired = r;
}

void NxVideoDriver::retireTexture(NxTexture * texture)
{
	if(texture)
		retire(texture, nullptr);
}

void NxVideoDriver::retireMesh(NxMesh * mesh)
{
	if(mesh)
		retire(nullptr, mesh);
}

void NxVideoDriver::releaseRetired(uint64_t completedSerial)
{
	MutexLock guard(retireLock);

	Retired ** link = &retired;
	while(*link)
	{
		Retired * r = *link;
		if(r->serial > completedSerial)
		{
			link = &r->next;
			continue;
		}

		*link = r->next;
		if(r->texture)
		{
			imageHeap.free(r->texture->block);
			freeDescriptors[freeDescriptorCount++] = (uint16_t)r->texture->descriptor;
			delete r->texture;
		}
		if(r->mesh)
		{
			meshHeap.free(r->mesh->block);
			delete r->mesh;
		}
		delete r;
	}
}

NxMesh * NxVideoDriver::createMesh(const MeshVertex * vertices, size_t count)
{
	count -= count % 3;
	if(!vertices || count == 0)
		return nullptr;

	NxMesh * mesh = new (std::nothrow) NxMesh();
	if(!mesh)
		return nullptr;

	if(!meshHeap.alloc((uint32_t)(count * sizeof(NxVertex)), 16, mesh->block))
	{
		delete mesh;
		return nullptr;
	}
	mesh->count = (uint32_t)count;

	// NDC for an instance at the canvas origin at scale 1; drawMeshInstance() places it
	NxVertex * v = static_cast<NxVertex*>(meshHeap.cpuAddr(mesh->block));
	const float invW = 2.0f / screenWidth;
	const float invH = 2.0f / screenHeight;
	for(size_t i = 0; i < count; i++)
	{
		v[i].x = vertices[i].x * invW;
		v[i].y = vertices[i].y * invH;
		v[i].u = v[i].v = 0.0f;
		v[i].r = vertices[i].c.r; v[i].g = vertices[i].c.g; v[i].b = vertices[i].c.b; v[i].a = vertices[i].c.a;
	}
	return mesh;
}

/****************************************************************************
 * NxImageRenderer
 ***************************************************************************/
NxImageRenderer::NxImageRenderer(NxVideoDriver * driver_) : driver(driver_) {}

void * NxImageRenderer::createTexture(int width, int height)
{
	return driver->createTexture(width, height, false);
}

void NxImageRenderer::loadTextureData(void * texture, const uint8_t * rgba, int width, int height)
{
	if(!texture || !rgba || width <= 0 || height <= 0)
		return;
	driver->uploadTexture(static_cast<NxTexture*>(texture), rgba, width, height, width * 4);
}

namespace
{
	struct SourceFill { ImageRenderer::PixelSourceFn source; void * userdata; int width, height; };

	void FillFromSource(uint8_t * dst, void * context)
	{
		const SourceFill & f = *static_cast<SourceFill *>(context);
		PixelColor c;
		for(int y = 0; y < f.height; y++)
		{
			for(int x = 0; x < f.width; x++)
			{
				f.source(x, y, &c, f.userdata);
				*dst++ = c.r;
				*dst++ = c.g;
				*dst++ = c.b;
				*dst++ = c.a;
			}
		}
	}
}

void NxImageRenderer::fillTexture(void * texture, int width, int height, PixelSourceFn source, void * userdata)
{
	if(!texture || !source || width <= 0 || height <= 0)
		return;

	// The source's pixels are written straight into the upload memory: no row-major copy of the whole texture
	SourceFill fill = { source, userdata, width, height };
	driver->uploadTextureFilled(static_cast<NxTexture*>(texture), width, height, FillFromSource, &fill);
}

void NxImageRenderer::drawTextureQuad(void * texture, uint16_t, uint16_t, const float corners[8], const float uvs[8], uint8_t alpha)
{
	if(!texture || !driver->isForeground())
		return;

	driver->drawQuad(NxVideoDriver::Pipeline::Texture, static_cast<NxTexture*>(texture), corners, PixelColor{ 255, 255, 255, alpha }, uvs);
}

bool NxImageRenderer::canReuseTexture(int allocWidth, int allocHeight, int width, int height) const
{
	return width == allocWidth && height == allocHeight;
}

void NxImageRenderer::destroyTexture(void * texture)
{
	driver->retireTexture(static_cast<NxTexture*>(texture));
}

void NxImageRenderer::drawTexture(void * texture, float xpos, float ypos, uint16_t width, uint16_t height, float degrees, float scaleX, float scaleY, uint8_t alpha)
{
	if(!texture || !driver->isForeground())
		return;

	float corners[8];
	QuadCorners(xpos, ypos, width, height, scaleX, scaleY, degrees, corners);
	driver->drawQuad(NxVideoDriver::Pipeline::Texture, static_cast<NxTexture*>(texture), corners, PixelColor{ 255, 255, 255, alpha });
}

void NxImageRenderer::drawRectangle(float x, float y, float width, float height, PixelColor color)
{
	if(!driver->isForeground())
		return;

	float corners[8];
	RectCorners(x, y, width, height, corners);
	driver->drawQuad(NxVideoDriver::Pipeline::Color, nullptr, corners, color);
}

void NxImageRenderer::drawMesh(const MeshVertex * vertices, size_t count)
{
	driver->drawMesh(vertices, count);
}

void * NxImageRenderer::createMesh(const MeshVertex * vertices, size_t count)
{
	return driver->createMesh(vertices, count);
}

void NxImageRenderer::destroyMesh(void * mesh)
{
	driver->retireMesh(static_cast<NxMesh*>(mesh));
}

void NxImageRenderer::drawMeshInstance(void * mesh, float x, float y, float scaleX, float scaleY)
{
	driver->drawMeshInstance(static_cast<const NxMesh*>(mesh), x, y, scaleX, scaleY);
}

/****************************************************************************
 * NxGlyphRenderer
 ***************************************************************************/
NxGlyphRenderer::NxGlyphRenderer(NxVideoDriver * driver_) : driver(driver_) {}

void * NxGlyphRenderer::createTexture(uint16_t width, uint16_t height)
{
	return driver->createTexture(width, height, true);
}

void NxGlyphRenderer::loadTextureData(void * texture, FT_Bitmap * bitmap)
{
	if(!texture || !bitmap || !bitmap->buffer || bitmap->width == 0 || bitmap->rows == 0)
		return;

	const int pitch = bitmap->pitch < 0 ? -bitmap->pitch : bitmap->pitch;
	driver->uploadTexture(static_cast<NxTexture*>(texture), bitmap->buffer, (int)bitmap->width, (int)bitmap->rows, pitch ? pitch : (int)bitmap->width);
}

void NxGlyphRenderer::destroyTexture(void * texture)
{
	driver->retireTexture(static_cast<NxTexture*>(texture));
}

void NxGlyphRenderer::drawQuad(void * texture, int16_t screenX, int16_t screenY, uint16_t width, uint16_t height, const PixelColor & color)
{
	drawQuadF(texture, screenX, screenY, width, height, color);
}

void NxGlyphRenderer::drawQuadF(void * texture, float x, float y, float width, float height, const PixelColor & color)
{
	if(!texture || !driver->isForeground())
		return;

	float corners[8];
	RectCorners(x, y, width, height, corners);
	driver->drawQuad(NxVideoDriver::Pipeline::Glyph, static_cast<NxTexture*>(texture), corners, color);
}

void NxGlyphRenderer::drawFeature(int16_t screenX, int16_t screenY, uint16_t width, uint16_t height, const PixelColor & color)
{
	if(!driver->isForeground())
		return;

	float corners[8];
	RectCorners(screenX, screenY, width, height, corners);
	driver->drawQuad(NxVideoDriver::Pipeline::Color, nullptr, corners, color);
}
