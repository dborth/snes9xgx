/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * SdlEmulatorAudio.cpp
 ***************************************************************************/
#include <string.h>
#include "SdlEmulatorAudio.h"
#include "../Platform.h"

// Declared here rather than by including the core's headers, whose types would otherwise be pulled
// into this file along with SDL's. These are the core's own functions (apu/apu.h) and its sound
// playback rate and turbo flag (snes9x.h, see SdlEmulatorSettings.cpp).
void S9xSetSamplesAvailableCallback(void (*callback)(void *), void *data);
void S9xUpdateDynamicRate(double rate);
void S9xFinalizeSamples();
int S9xGetSampleCount();
unsigned char S9xMixSamples(unsigned char *buffer, int sample_count);
int SdlSnesPlaybackRate();
bool SdlSnesTurboMode();

// Dynamic-rate control: nudge the emulated sample rate up or down slightly to
// keep the number of unplayed (queued) buffers within a comfortable band,
// preventing both buffer underruns (audio gaps) and overruns (added latency).
// Identical constants/hysteresis to the other backends.
#define UNPLAYED_HIGH_WATER 8       // above this we are building latency, slow down
#define UNPLAYED_HIGH_RELEASE 6     // stay slow until the queue drains back to here
#define UNPLAYED_LOW_RELEASE 6      // stay fast until the queue fills back to here
#define UNPLAYED_LOW_WATER 4        // below this we risk an underrun, speed up
#define UNPLAYED_START_LEVEL 4      // queue at least this many buffers before starting playback
#define RATE_SLOW_DOWN 1.005        // emit samples slightly slower to drain the queue
#define RATE_SPEED_UP 0.995         // emit samples slightly faster to fill the queue
#define RATE_NEUTRAL 1.0

// Maximum allowed queued buffers (12 out of 16).
#define MAX_QUEUED_BUFFERS 12

namespace
{
	inline bool isForeground() { return platform->getStatus() == Status::Running; }

	// The single SdlEmulatorAudio currently registered with the S9x sample-ready trampoline below.
	// There is only ever one emulator audio backend alive at a time.
	SdlEmulatorAudio* instance = nullptr;
}

void S9xAudioCallback(void *)
{
	if (instance)
		instance->audioCallback();
}

SdlEmulatorAudio::SdlEmulatorAudio()
{
	memset(mixScratch, 0, sizeof(mixScratch));
	memset(dummy, 0, sizeof(dummy));
	memset(outScratch, 0, sizeof(outScratch));
	instance = this;
}

SdlEmulatorAudio::~SdlEmulatorAudio()
{
	shutdown();
	if (instance == this)
		instance = nullptr;
}

void SdlEmulatorAudio::init()
{
	S9xSetSamplesAvailableCallback(S9xAudioCallback, NULL);
	resetAudio();
}

// (Re)makes the stream for the core's playback rate, which can change in the Audio options. Lock held.
bool SdlEmulatorAudio::prepareStream()
{
	int rate = SdlSnesPlaybackRate();
	if (rate <= 0)
		rate = 32000;

	if (stream && streamRate == rate)
	{
		SDL_ClearAudioStream(stream);
		return true;
	}

	if (stream)
	{
		SDL_DestroyAudioStream(stream);
		stream = nullptr;
	}

	SDL_AudioSpec source = {};
	source.format = SDL_AUDIO_S16;
	source.channels = 2;
	source.freq = rate;
	SDL_AudioSpec target = {};
	target.format = SDL_AUDIO_S16;
	target.channels = 2;
	target.freq = OUTPUT_RATE;

	stream = SDL_CreateAudioStream(&source, &target);
	streamRate = stream ? rate : 0;
	return stream != nullptr;
}

void SdlEmulatorAudio::resetAudio()
{
	// Called when loading a new game - wipe any stale buffered audio so playback
	// doesn't open with leftovers from whatever was running before.
	MutexLock guard(lock);
	turboDrop = false;
	rateState = RATE_STATE_NEUTRAL;
	playing = false;
	ready = prepareStream();
}

void SdlEmulatorAudio::stopAudio()
{
	MutexLock guard(lock);
	enabled = false;
	playing = false;
}

void SdlEmulatorAudio::startAudio()
{
	MutexLock guard(lock);
	enabled = true;

	// A changed playback rate (the Audio options) needs the stream made again at the new rate
	if (ready && streamRate != SdlSnesPlaybackRate() && SdlSnesPlaybackRate() > 0)
	{
		playing = false;
		ready = prepareStream();
	}
}

void SdlEmulatorAudio::shutdown()
{
	MutexLock guard(lock);
	if (stream)
	{
		SDL_DestroyAudioStream(stream);
		stream = nullptr;
	}
	ready = false;
	playing = false;
}

// Whole chunks (core-rate frames) waiting to be played. What the stream has not given out yet is
// counted by the size of the output it will make, which is converted back to the core's rate
uint32_t SdlEmulatorAudio::getUnplayedBuffers()
{
	if (!stream)
		return 0;
	const int availableBytes = SDL_GetAudioStreamAvailable(stream);
	if (availableBytes <= 0)
		return 0;
	const uint64_t outputFrames = (uint64_t)availableBytes / (2 * sizeof(int16_t));
	return (uint32_t)((outputFrames * (uint64_t)streamRate / OUTPUT_RATE) / CHUNK_FRAMES);
}

void SdlEmulatorAudio::audioCallback()
{
	MutexLock guard(lock);
	if (!ready || !stream)
		return;

	// Drop samples rather than let the core's buffer back up while there is no foreground
	const bool foreground = isForeground();

	int unplayed = (int)getUnplayedBuffers();
	double rate = RATE_NEUTRAL;

	if (SdlSnesTurboMode())
	{
		rateState = RATE_STATE_NEUTRAL;

		// fast-forward hysteresis:
		// If dropping, keep dropping until the queue drains to 4.
		// If capturing, keep capturing until the queue fills to 12.
		if (turboDrop && unplayed <= UNPLAYED_LOW_WATER)
			turboDrop = false;
		else if (!turboDrop && unplayed >= MAX_QUEUED_BUFFERS)
			turboDrop = true;
	}
	else
	{
		turboDrop = false; // Always reset when leaving turbo

		// Only steer while the mixer is actually draining the queue
		if (!playing)
			rateState = RATE_STATE_NEUTRAL;

		if (rateState == RATE_STATE_DRAINING && unplayed <= UNPLAYED_HIGH_RELEASE)
			rateState = RATE_STATE_NEUTRAL;
		else if (rateState == RATE_STATE_FILLING && unplayed >= UNPLAYED_LOW_RELEASE)
			rateState = RATE_STATE_NEUTRAL;

		if (playing)
		{
			if (unplayed > UNPLAYED_HIGH_WATER)
				rateState = RATE_STATE_DRAINING;
			else if (unplayed < UNPLAYED_LOW_WATER)
				rateState = RATE_STATE_FILLING;
		}

		if (rateState == RATE_STATE_DRAINING)
			rate = RATE_SLOW_DOWN;
		else if (rateState == RATE_STATE_FILLING)
			rate = RATE_SPEED_UP;
	}

	S9xUpdateDynamicRate(rate);
	S9xFinalizeSamples();

	while (S9xGetSampleCount() >= (int)CHUNK_SAMPLES)
	{
		unplayed = (int)getUnplayedBuffers();

		if (foreground && !turboDrop && unplayed < MAX_QUEUED_BUFFERS)
		{
			// The core mixes interleaved stereo, which is exactly what the stream takes
			S9xMixSamples(reinterpret_cast<unsigned char *>(mixScratch), CHUNK_SAMPLES);
			SDL_PutAudioStreamData(stream, mixScratch, CHUNK_SAMPLES * sizeof(int16_t));

			// Initial pre-roll / priming, and restart after the queue ran dry
			if (enabled && !playing && getUnplayedBuffers() >= UNPLAYED_START_LEVEL)
				playing = true;
		}
		else
		{
			// The queue is full (Turbo mode running faster than real-time playback), or nothing is
			// listening. Safely drop excess samples to keep APU emulation moving.
			S9xMixSamples(reinterpret_cast<unsigned char *>(dummy), CHUNK_SAMPLES);
		}
	}
}

void SdlEmulatorAudio::mixInto(float * mix, int frames)
{
	MutexLock guard(lock);

	if (!enabled || !playing || !stream)
		return;

	if (!isForeground())
	{
		// Lost the foreground - stop driving the output rather than playing in the background
		playing = false;
		return;
	}

	const int perPass = (int)(sizeof(outScratch) / (2 * sizeof(int16_t)));
	const float scale = 1.0f / 32768.0f;

	while (frames > 0)
	{
		const int want = frames < perPass ? frames : perPass;
		const int got = SDL_GetAudioStreamData(stream, outScratch, want * 2 * (int)sizeof(int16_t));
		const int gotFrames = got > 0 ? got / (2 * (int)sizeof(int16_t)) : 0;

		for (int i = 0; i < gotFrames * 2; i++)
			mix[i] += outScratch[i] * scale;

		mix += gotFrames * 2;
		frames -= gotFrames;

		if (gotFrames < want)
		{
			// Ran dry: wait for UNPLAYED_START_LEVEL again rather than stutter through a queue that
			// is refilling a frame at a time. (The resampler holds back a few frames of its own,
			// so only a stream that holds nothing is dry.)
			if (SDL_GetAudioStreamAvailable(stream) <= 0)
				playing = false;
			break;
		}
	}
}
