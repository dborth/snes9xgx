/****************************************************************************
 * libgui host preview
 * HostPlatform.cpp
 *
 * Settings come from the environment (the Makefile sets them):
 *   PREVIEW_SCRIPT  script to run (see README.md)
 *   PREVIEW_OUT     folder for the PNGs (default "out")
 *   PREVIEW_SCALE   pixels per design unit (default 1.5)
 *   PREVIEW_SD      1: the art is the SD set, one pixel per design unit (make SD=1)
 *   PREVIEW_WIDE    1 for a 16:9 screen
 ***************************************************************************/
#include <png.h>
#include <algorithm>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>
#include <sys/stat.h>

#include "HostPlatform.h"
#include "drivers/AudioDriver.h"
#include "drivers/InputController.h"
#include "drivers/InputDriver.h"
#include "drivers/VideoDriver.h"

// controllers connected in the preview (the "pads" script command)
static int padCount = 1;
static uint32_t padBattery = 0; // percent, from the "battery" command; 0 reports none

namespace {

const char * Env(const char * name, const char * fallback)
{
	const char * value = getenv(name);
	return value && value[0] ? value : fallback;
}

// ---------------------------------------------------------------- frame buffer
int fbW, fbH;
std::vector<uint8_t> fb; // RGB
float scaleXY = 1.5f;

inline void Blend(int x, int y, float r, float g, float b, float a)
{
	if(x < 0 || y < 0 || x >= fbW || y >= fbH || a <= 0.0f)
		return;
	uint8_t * d = &fb[((size_t)y * fbW + x) * 3];
	d[0] = (uint8_t)(r * a + d[0] * (1 - a) + 0.5f);
	d[1] = (uint8_t)(g * a + d[1] * (1 - a) + 0.5f);
	d[2] = (uint8_t)(b * a + d[2] * (1 - a) + 0.5f);
}

// top-left fill rule, so the shared edge of two translucent triangles blends once
struct Tex { int w, h; std::vector<uint8_t> px; }; // RGBA (images) or coverage (glyphs)
struct V { float x, y, r, g, b, a; };
inline float Edge(const V& a, const V& b, float x, float y) { return (x - a.x) * (b.y - a.y) - (y - a.y) * (b.x - a.x); }
inline bool TopLeft(const V& a, const V& b) { return (a.y == b.y && b.x < a.x) || b.y < a.y; }

// with a texture, r and g are its coordinates (0..1) and a the opacity
void Triangle(V a, V b, V c, const Tex * tex = nullptr)
{
	float area = Edge(a, b, c.x, c.y);
	if(area == 0.0f)
		return;
	if(area < 0.0f) { std::swap(b, c); area = -area; }
	const int x0 = std::max(0, (int)std::floor(std::min({a.x, b.x, c.x})));
	const int x1 = std::min(fbW - 1, (int)std::ceil(std::max({a.x, b.x, c.x})));
	const int y0 = std::max(0, (int)std::floor(std::min({a.y, b.y, c.y})));
	const int y1 = std::min(fbH - 1, (int)std::ceil(std::max({a.y, b.y, c.y})));
	const float bias0 = TopLeft(b, c) ? 0.0f : -1e-4f, bias1 = TopLeft(c, a) ? 0.0f : -1e-4f, bias2 = TopLeft(a, b) ? 0.0f : -1e-4f;
	for(int y = y0; y <= y1; y++)
		for(int x = x0; x <= x1; x++)
		{
			const float px = x + 0.5f, py = y + 0.5f;
			const float w0 = Edge(b, c, px, py), w1 = Edge(c, a, px, py), w2 = Edge(a, b, px, py);
			if(w0 + bias0 < 0 || w1 + bias1 < 0 || w2 + bias2 < 0)
				continue;
			const float l0 = w0 / area, l1 = w1 / area, l2 = w2 / area;
			float r = a.r * l0 + b.r * l1 + c.r * l2, g = a.g * l0 + b.g * l1 + c.g * l2, bl = a.b * l0 + b.b * l1 + c.b * l2;
			float al = (a.a * l0 + b.a * l1 + c.a * l2) / 255.0f;
			if(tex)
			{
				const int tx = std::min(tex->w - 1, std::max(0, (int)(r * tex->w))), ty = std::min(tex->h - 1, std::max(0, (int)(g * tex->h)));
				const uint8_t * t = &tex->px[((size_t)ty * tex->w + tx) * 4];
				r = t[0]; g = t[1]; bl = t[2]; al *= t[3] / 255.0f;
			}
			Blend(x, y, r, g, bl, al);
		}
}

void Rect(float x, float y, float w, float h, PixelColor c)
{
	const int x0 = std::lround(x * scaleXY), x1 = std::lround((x + w) * scaleXY);
	const int y0 = std::lround(y * scaleXY), y1 = std::lround((y + h) * scaleXY);
	for(int py = std::max(0, y0); py < std::min(fbH, y1); py++)
		for(int px = std::max(0, x0); px < std::min(fbW, x1); px++)
			Blend(px, py, c.r, c.g, c.b, c.a / 255.0f);
}

// a textured quad given by its top left, size (design units), rotation and scale about the center; bilinear
void Quad(const Tex& t, bool glyph, float x, float y, float w, float h, float degrees, float sx, float sy, PixelColor tint)
{
	const float cx = (x + w * 0.5f) * scaleXY, cy = (y + h * 0.5f) * scaleXY;
	const float hw = w * 0.5f * scaleXY * sx, hh = h * 0.5f * scaleXY * sy;
	if(hw == 0 || hh == 0 || t.w <= 0 || t.h <= 0)
		return;
	const float rad = degrees * 3.14159265f / 180.0f, cs = std::cos(rad), sn = std::sin(rad);
	const float ex = std::fabs(hw * cs) + std::fabs(hh * sn), ey = std::fabs(hw * sn) + std::fabs(hh * cs);
	for(int py = std::max(0, (int)std::floor(cy - ey)); py <= std::min(fbH - 1, (int)std::ceil(cy + ey)); py++)
		for(int px = std::max(0, (int)std::floor(cx - ex)); px <= std::min(fbW - 1, (int)std::ceil(cx + ex)); px++)
		{
			const float dx = px + 0.5f - cx, dy = py + 0.5f - cy;
			const float lx = dx * cs + dy * sn, ly = -dx * sn + dy * cs;
			if(std::fabs(lx) > std::fabs(hw) || std::fabs(ly) > std::fabs(hh))
				continue;
			const float u = (lx / hw * 0.5f + 0.5f) * t.w - 0.5f, v = (ly / hh * 0.5f + 0.5f) * t.h - 0.5f;
			const int u0 = (int)std::floor(u), v0 = (int)std::floor(v);
			const float fu = u - u0, fv = v - v0;
			float acc[4] = { 0, 0, 0, 0 };
			for(int j = 0; j < 2; j++)
				for(int i = 0; i < 2; i++)
				{
					const float k = (i ? fu : 1 - fu) * (j ? fv : 1 - fv);
					const int tx = std::min(t.w - 1, std::max(0, u0 + i)), ty = std::min(t.h - 1, std::max(0, v0 + j));
					if(glyph)
						acc[3] += t.px[(size_t)ty * t.w + tx] * k;
					else
					{
						const uint8_t * s = &t.px[((size_t)ty * t.w + tx) * 4];
						const float a = s[3] * k;
						acc[0] += s[0] * a; acc[1] += s[1] * a; acc[2] += s[2] * a; acc[3] += a;
					}
				}
			if(acc[3] <= 0)
				continue;
			if(glyph)
				Blend(px, py, tint.r, tint.g, tint.b, acc[3] * tint.a / (255.0f * 255.0f));
			else
				Blend(px, py, acc[0] / acc[3], acc[1] / acc[3], acc[2] / acc[3], acc[3] * tint.a / (255.0f * 255.0f));
		}
}

class HostImages : public ImageRenderer
{
	public:
		void * createTexture(int w, int h) override { return new Tex{w, h, std::vector<uint8_t>((size_t)w * h * 4)}; }
		void loadTextureData(void * t, const uint8_t * rgba, int w, int h) override
		{
			Tex * x = (Tex *)t;
			x->w = w; x->h = h;
			x->px.assign(rgba, rgba + (size_t)w * h * 4);
		}
		void destroyTexture(void * t) override { delete (Tex *)t; }
		// procedural textures, in the applications' copies of the interface
		void fillTexture(void * t, int w, int h, void (*source)(int, int, PixelColor *, void *), void * ctx)
		{
			Tex * x = (Tex *)t;
			x->w = w; x->h = h;
			x->px.resize((size_t)w * h * 4);
			for(int j = 0; j < h; j++)
				for(int i = 0; i < w; i++)
				{
					PixelColor c;
					source(i, j, &c, ctx);
					uint8_t * d = &x->px[((size_t)j * w + i) * 4];
					d[0] = c.r; d[1] = c.g; d[2] = c.b; d[3] = c.a;
				}
		}
		// any four cornered shape (the cover flow): two triangles, texture mapped without perspective
		void drawTextureQuad(void * t, uint16_t, uint16_t, const float c[8], const float uv[8], uint8_t alpha)
		{
			const Tex& tex = *(Tex *)t;
			const int order[2][3] = { {0, 1, 2}, {0, 2, 3} };
			for(const auto& tri : order)
			{
				V v[3];
				for(int i = 0; i < 3; i++) // u, v travel in r, g
					v[i] = V{ c[tri[i] * 2] * scaleXY, c[tri[i] * 2 + 1] * scaleXY, uv[tri[i] * 2], uv[tri[i] * 2 + 1], 0, (float)alpha };
				Triangle(v[0], v[1], v[2], &tex);
			}
		}
		void drawTexture(void * t, float x, float y, uint16_t w, uint16_t h, float degrees, float sx, float sy, uint8_t alpha) override
		{
			Quad(*(Tex *)t, false, x, y, w, h, degrees, sx, sy, PixelColor{255, 255, 255, alpha});
		}
		void drawRectangle(float x, float y, float w, float h, PixelColor c) override { Rect(x, y, w, h, c); }
		void drawMesh(const MeshVertex * v, size_t count) override
		{
			auto vert = [](const MeshVertex& m) { return V{ m.x * scaleXY, m.y * scaleXY, (float)m.c.r, (float)m.c.g, (float)m.c.b, (float)m.c.a }; };
			for(size_t i = 0; i + 2 < count; i += 3)
				Triangle(vert(v[i]), vert(v[i + 1]), vert(v[i + 2]));
		}
};

class HostGlyphs : public GlyphRenderer
{
	public:
		void * createTexture(uint16_t w, uint16_t h) override { return new Tex{w, h, std::vector<uint8_t>((size_t)w * h)}; }
		void loadTextureData(void * t, FT_Bitmap * b) override
		{
			Tex * x = (Tex *)t;
			for(unsigned j = 0; j < b->rows && j < (unsigned)x->h; j++)
				for(unsigned i = 0; i < b->width && i < (unsigned)x->w; i++)
					x->px[(size_t)j * x->w + i] = b->buffer[(ptrdiff_t)j * b->pitch + i];
		}
		void destroyTexture(void * t) override { delete (Tex *)t; }
		void drawQuad(void * t, int16_t x, int16_t y, uint16_t w, uint16_t h, const PixelColor& c) override { drawQuadF(t, x, y, w, h, c); }
		void drawQuadF(void * t, float x, float y, float w, float h, const PixelColor& c) override { Quad(*(Tex *)t, true, x, y, w, h, 0, 1, 1, c); }
		void drawFeature(int16_t x, int16_t y, uint16_t w, uint16_t h, const PixelColor& c) override { Rect(x, y, w, h, c); }
};

bool SavePng(const std::string& path)
{
	png_image image;
	memset(&image, 0, sizeof(image));
	image.version = PNG_IMAGE_VERSION;
	image.width = fbW;
	image.height = fbH;
	image.format = PNG_FORMAT_RGB;
	return png_image_write_to_file(&image, path.c_str(), 0, fb.data(), 0, nullptr) != 0;
}

// ---------------------------------------------------------------- script
int canvasW = 640, canvasH = 480;

struct Button { const char * name; uint32_t mask; };
const Button buttons[] = {
	{"a", INPUT_BTN_A}, {"b", INPUT_BTN_B}, {"x", INPUT_BTN_X}, {"y", INPUT_BTN_Y}, {"1", INPUT_BTN_1}, {"2", INPUT_BTN_2},
	{"up", INPUT_BTN_UP}, {"down", INPUT_BTN_DOWN}, {"left", INPUT_BTN_LEFT}, {"right", INPUT_BTN_RIGHT},
	{"plus", INPUT_BTN_PLUS}, {"minus", INPUT_BTN_MINUS}, {"home", INPUT_BTN_HOME},
	{"l", INPUT_TRIGGER_L}, {"r", INPUT_TRIGGER_R}, {"zl", INPUT_TRIGGER_ZL}, {"zr", INPUT_TRIGGER_ZR}
};

// one frame of input
struct Step
{
	uint32_t held = 0;
	bool pointer = false;
	float x = 0, y = 0;
	float stickX = 0, stickY = 0; // left analog stick, -1 to 1, y up
	std::string snap; // save this frame under this name
};

std::vector<Step> steps;
size_t stepAt = 0;

[[noreturn]] void Fail(const std::string& message)
{
	fprintf(stderr, "preview: %s\n", message.c_str());
	fflush(nullptr);
	_exit(1);
}

// Every command becomes a run of frames, so the script is checked before anything starts
void LoadScript(const char * path)
{
	std::ifstream file(path);
	if(!file)
		Fail(std::string("cannot open script ") + path);

	Step state; // what carries on from frame to frame (the pointer)
	auto frames = [&](int n, uint32_t held) {
		for(int i = 0; i < n; i++)
		{
			Step s = state;
			s.held = held;
			steps.push_back(s);
		}
	};
	auto mask = [&](const std::string& name) -> uint32_t {
		for(const Button& b : buttons)
			if(name == b.name)
				return b.mask;
		Fail("unknown button \"" + name + "\"");
	};

	// x is from the left edge, or "r<n>" from the right edge, or "c<+n|-n>" from the middle, so that one
	// script works on both screen shapes
	auto readX = [&](std::istringstream& in) -> float {
		std::string t;
		if(!(in >> t))
			Fail("missing coordinate");
		if(t[0] == 'r')
			return canvasW - (float)atof(t.c_str() + 1);
		if(t[0] == 'c')
			return canvasW * 0.5f + (float)atof(t.c_str() + 1);
		return (float)atof(t.c_str());
	};

	std::string line;
	int number = 0;
	while(std::getline(file, line))
	{
		number++;
		std::istringstream in(line.substr(0, line.find('#')));
		std::string cmd, arg;
		if(!(in >> cmd))
			continue;
		if(cmd == "wait") { int n = 1; in >> n; frames(n, 0); }
		else if(cmd == "pads") { in >> padCount; frames(4, 0); }
		else if(cmd == "battery") { in >> padBattery; frames(4, 0); }
		else if(cmd == "press")
		{
			int times = 1;
			in >> arg >> times;
			for(int i = 0; i < times; i++) { frames(2, mask(arg)); frames(8, 0); }
		}
		else if(cmd == "hold") { int n = 30; in >> arg >> n; frames(n, mask(arg)); frames(2, 0); }
		else if(cmd == "stick")
		{
			float x = 0, y = 0;
			int n = 30;
			in >> x >> y >> n;
			state.stickX = x; state.stickY = y;
			frames(n, 0);
			state.stickX = state.stickY = 0;
			frames(2, 0);
		}
		else if(cmd == "point") { state.x = readX(in); in >> state.y; state.pointer = true; frames(6, 0); }
		else if(cmd == "nopoint") { state.pointer = false; frames(2, 0); }
		else if(cmd == "click")
		{
			state.x = readX(in); in >> state.y;
			state.pointer = true;
			frames(6, 0); frames(2, INPUT_BTN_A); frames(8, 0);
			state.pointer = false;
		}
		else if(cmd == "snap")
		{
			in >> arg;
			frames(1, 0);
			steps.back().snap = arg;
		}
		else
			Fail("unknown command \"" + cmd + "\" on line " + std::to_string(number));
	}
}

// ---------------------------------------------------------------- drivers
uint32_t frameTimer = 0;
Step current;

void Watchdog(int)
{
	const char message[] = "preview: no frame for 20 s: the menu is stuck or waiting on something the host lacks\n";
	(void)!write(2, message, sizeof(message) - 1);
	abort(); // leaves a core / sanitizer trace of where it is
}

// The application calls this once per frame: take the screenshot, then move the script on
void EndFrame()
{
	alarm(20);
	frameTimer++;
	if(!current.snap.empty())
	{
		const std::string path = std::string(Env("PREVIEW_OUT", "out")) + "/" + current.snap + ".png";
		if(!SavePng(path))
			Fail("cannot write " + path);
		printf("wrote %s\n", path.c_str());
	}
	if(stepAt >= steps.size())
	{
		fflush(nullptr);
		_exit(0); // the menu's threads are still running: there is nothing to tear down for
	}
	current = steps[stepAt++];
	std::fill(fb.begin(), fb.end(), 0);
	usleep(16667); // animations and key repeat run on the real clock
}

} // namespace

#ifdef HOST_EMULATOR
// a plain backdrop stands in for the game
void HostGameFrame()
{
	Rect(0, 0, canvasW, canvasH, PixelColor{40, 44, 52, 255});
	EndFrame();
}
#endif

class HostVideo : public VideoDriver
{
	public:
		void init(int height, DisplayAspect aspect = DisplayAspect::Auto) override
		{
			const bool wide = aspect == DisplayAspect::Wide || (aspect == DisplayAspect::Auto && atoi(Env("PREVIEW_WIDE", "0")));
			canvasH = height;
			canvasW = ViewTransform::CanvasWidth(height, wide ? 16.0f / 9.0f : 4.0f / 3.0f);
			scaleXY = (float)atof(Env("PREVIEW_SCALE", "1.5"));
			fbW = (int)std::lround(canvasW * scaleXY);
			fbH = (int)std::lround(canvasH * scaleXY);
			fb.assign((size_t)fbW * fbH * 3, 0);
			setView(ViewTransform::Fit(canvasW, canvasH, fbW, fbH, (float)fbW / fbH));
		}
		void shutdown() override {}
		void render() { EndFrame(); }          // libgui
		void renderMenu() { EndFrame(); }      // the emulators
		void startMenuVideo() {}
		void clearScreen(const PixelColor& c) override { Rect(0, 0, canvasW, canvasH, PixelColor{c.r, c.g, c.b, 255}); }
		int getScreenWidth() const override { return canvasW; }
		int getScreenHeight() const override { return canvasH; }
		uint32_t getFrameTimer() override { return frameTimer; }
		// in the applications' copies of the interface, for pacing the emulation
		void setFrameTimer(uint32_t t) { frameTimer = t; }
		void limitFrameTimer(uint32_t) {}
		void consumeFrameTick() {}
		int getRefreshRate() const override { return 60; }
		float getDeltaTime() const override { return 1.0f / 60.0f; }
		ImageRenderer* getImageRenderer() override { return &images; }
		GlyphRenderer* getGlyphRenderer() override { return &glyphs; }
#ifdef HOST_EMULATOR
		EmulatorVideoDriver* getEmulatorVideo() override { return HostEmulatorVideo(); }
#endif
	private:
		HostImages images;
		HostGlyphs glyphs;
};

// silent
class HostAudio : public AudioDriver
{
	public:
		void init() override {}
		void shutdown() override {}
		void start() {}
		void stop() {}
		void startMenuAudio() {}
		void stopMenuAudio() {}
		void startEmulatorAudio() {}
		void stopEmulatorAudio() {}
#ifdef HOST_EMULATOR
		EmulatorAudioDriver* getEmulatorAudio() override { return HostEmulatorAudio(); }
#endif
		int32_t playVoice(const uint8_t *, int32_t, int) override { return -1; }
		void stopVoice(int32_t) override {}
		void pauseVoice(int32_t) override {}
		void resumeVoice(int32_t) override {}
		bool isVoicePlaying(int32_t) override { return false; }
		void setVoiceVolume(int32_t, int) override {}
		void playStream(const uint8_t *, int32_t, bool, int) override {}
		void stopStream() override {}
		void pauseStream() override {}
		void resumeStream() override {}
		bool isStreamPlaying() override { return false; }
		void setStreamVolume(int) override {}
};

// The pad on channel 0 is driven by the script, through the real InputController. "pads <n>" connects n - 1 idle ones
// beside it
class HostInput : public InputDriver
{
	public:
		void init() override { InitUserInputControllers(); }
		void shutdown() override {}
		void update() override
		{
			InputPadData data;
			const uint32_t hw = INPUT_HW_GAMEPAD;
			data.hw_connected[hw] = true;
			data.buttons_h = data.hw_buttons_h[hw] = current.held;
			data.buttons_d = data.hw_buttons_d[hw] = current.held & ~held;
			data.buttons_r = data.hw_buttons_r[hw] = held & ~current.held;
#ifdef HOST_EMULATOR
			data.external_pad = true; // the applications tell a pad from a handheld's own controls
#endif
			data.stickX = data.hw_stickX[hw] = current.stickX;
			data.stickY = data.hw_stickY[hw] = current.stickY;
			data.hw_battery_level[hw] = padBattery;
			data.validPointer = current.pointer;
			data.cursor_x = current.x;
			data.cursor_y = current.y;
			held = current.held;
			for(int i = 0; i < 4; i++)
				{
					InputPadData other;
					if(i > 0 && i < padCount)
					{
						other.hw_connected[INPUT_HW_GAMEPAD] = true;
						other.hw_battery_level[INPUT_HW_GAMEPAD] = padBattery;
#ifdef HOST_EMULATOR
						other.external_pad = true;
#endif
					}
					controller[i]->update(i == 0 ? data : other, 1.0f / 60.0f);
				}
		}
		void setRumble(int, bool) override {}
		void setGameRumble(int, int) {} // vbagx
		void ensureGameRumble(int, int) {}
		void setContinuousRumble(int, bool) {}
	protected:
		void stopAllRumble() override {}
	private:
		uint32_t held = 0;
};

void HostPlatform::init(const PlatformConfig& config)
{
	this->config = config;
	if(atoi(Env("PREVIEW_SD", "0")))
		this->config.assetScale = 1.0f;
	mkdir(Env("PREVIEW_OUT", "out"), 0777);
	signal(SIGALRM, Watchdog);
	alarm(20);

	threads = new SdlThreadDriver();
	threads->init();
	video = new HostVideo();
	video->init(config.canvasHeight, config.displayAspect);
	LoadScript(Env("PREVIEW_SCRIPT", "scripts/main.txt"));
	audio = new HostAudio();
	input = new HostInput();
	input->init();
	fileSystem = new SdlFileSystemDriver();
#ifdef HOST_EMULATOR
	fileSystem->setAppFolder(config.appFolder);
#endif
	fileSystem->init();
}

AudioDriver* HostPlatform::getAudio() { return audio; }
VideoDriver* HostPlatform::getVideo() { return video; }
InputDriver* HostPlatform::getInput() { return input; }
SystemEvent HostPlatform::getSystemEvent() { return status == Status::Exiting ? SystemEvent::ShutdownRequested : SystemEvent::None; }
void HostPlatform::requestExit() { fflush(nullptr); _exit(0); }
void HostPlatform::requestExit(int, bool) { requestExit(); }
