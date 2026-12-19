/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * NxEmulatorAudio.cpp
 ***************************************************************************/
#include "NxSwitch.h"
#include <string.h>
#include "NxEmulatorAudio.h"
#include "../Platform.h"
#include "../Mutex.h"

// Declared here rather than by including the core's headers: their u8..u64 typedefs clash with libnx's.
// These are the core's own functions (apu/apu.h) and its sound playback rate and turbo flag (snes9x.h).
void S9xSetSamplesAvailableCallback(void (*callback)(void *), void *data);
void S9xUpdateDynamicRate(double rate);
void S9xFinalizeSamples();
int S9xGetSampleCount();
unsigned char S9xMixSamples(unsigned char *buffer, int sample_count);
int NxSnesPlaybackRate();   // Settings.SoundPlaybackRate, see NxEmulatorSettings.cpp
bool NxSnesTurboMode();     // Settings.TurboMode

// Dynamic-rate control: nudge the emulated sample rate up or down slightly to
// keep the number of unplayed (queued) buffers within a comfortable band,
// preventing both buffer underruns (audio gaps) and overruns (added latency).
// Identical constants/hysteresis to the other backends.
#define UNPLAYED_HIGH_WATER 8       // above this we are building latency, slow down
#define UNPLAYED_HIGH_RELEASE 6     // stay slow until the queue drains back to here
#define UNPLAYED_LOW_RELEASE 6      // stay fast until the queue fills back to here
#define UNPLAYED_LOW_WATER 4        // below this we risk an underrun, speed up
#define UNPLAYED_START_LEVEL 4      // queue at least this many buffers before starting the voice
#define RATE_SLOW_DOWN 1.005        // emit samples slightly slower to drain the queue
#define RATE_SPEED_UP 0.995         // emit samples slightly faster to fill the queue
#define RATE_NEUTRAL 1.0

// Maximum allowed queued buffers (12 out of 16).
// Leaves a mandatory 4-buffer safety zone ahead of the play position.
#define MAX_QUEUED_BUFFERS 12

// Below this many frames queued (three renderer frames) the voice is paused rather than starved
#define MIN_QUEUED_FRAMES 720

namespace
{
	inline bool isForeground() { return platform->getStatus() == Status::Running; }

	// The single NxEmulatorAudio currently registered with the S9x sample-ready trampoline below.
	// There is only ever one emulator audio backend alive at a time.
	NxEmulatorAudio* instance = nullptr;
}

void S9xAudioCallback(void *) {
	if (instance)
		instance->audioCallback();
}

NxEmulatorAudio::NxEmulatorAudio()
{
	memset(mixScratch, 0, sizeof(mixScratch));
	memset(dummy, 0, sizeof(dummy));
	instance = this;
}

NxEmulatorAudio::~NxEmulatorAudio()
{
	shutdown();
	if (instance == this)
		instance = nullptr;
}

void NxEmulatorAudio::attach(void * audrvDriver, Mutex * audrvLock, int voice, int16_t * ringMemory)
{
	driver = audrvDriver;
	lock = audrvLock;
	voiceId = voice;
	ring = ringMemory;
}

void NxEmulatorAudio::init()
{
	if (!driver || !lock || !ring)
		return;

	S9xSetSamplesAvailableCallback(S9xAudioCallback, NULL);
	resetAudio();
}

// (Re)creates the voice at the core's playback rate, with the ring as one looping wave buffer, left
// paused: it is unpaused when enough is queued, and paused again if the queue runs dry. Pausing rather
// than stopping keeps the play position, so the ring's read position is always the write position less
// what is queued. It must not play before then: nothing counts those samples, and the read position
// would stay ahead of where we think it is until the voice is made again.
bool NxEmulatorAudio::prepareVoice()
{
	LibnxAudioDriver * d = static_cast<LibnxAudioDriver *>(driver);

	voiceRate = NxSnesPlaybackRate();
	if (voiceRate <= 0)
		voiceRate = 32000;

	if (!audrvVoiceInit(d, voiceId, 2, PcmFormat_Int16, voiceRate))
		return false;

	audrvVoiceSetDestinationMix(d, voiceId, AUDREN_FINAL_MIX_ID);
	audrvVoiceSetMixFactor(d, voiceId, 1.0f, 0, 0);
	audrvVoiceSetMixFactor(d, voiceId, 0.0f, 0, 1);
	audrvVoiceSetMixFactor(d, voiceId, 0.0f, 1, 0);
	audrvVoiceSetMixFactor(d, voiceId, 1.0f, 1, 1);
	audrvVoiceSetVolume(d, voiceId, 1.0f);

	static AudioDriverWaveBuf waveBuf;
	memset(&waveBuf, 0, sizeof(waveBuf));
	waveBuf.data_raw = ring;
	waveBuf.size = RING_BYTES;
	waveBuf.start_sample_offset = 0;
	waveBuf.end_sample_offset = RING_FRAMES;
	waveBuf.is_looping = true;

	if (!audrvVoiceAddWaveBuf(d, voiceId, &waveBuf))
		return false;

	// Not audrvVoiceStart(): that is audrvVoiceSetPaused(false)
	audrvVoiceSetPaused(d, voiceId, true);

	voiceRunning = false;
	resyncPlayed = true;
	return true;
}

void NxEmulatorAudio::resetAudio()
{
	// Called when loading a new game - wipe any stale buffered audio so playback
	// doesn't open with leftovers from whatever was running before.
	if (!driver || !lock || !ring)
		return;

	MutexLock guard(*lock);

	memset(ring, 0, RING_BYTES);
	armDCacheFlush(ring, RING_BYTES);

	writeOffset = 0;
	writtenTotal = 0;
	playedTotal = 0;
	turboDrop = false;
	rateState = RATE_STATE_NEUTRAL;

	// The ring is played from the start again, at the playback rate the core is using now
	ready = prepareVoice();
}

void NxEmulatorAudio::stopAudio()
{
	if (!ready)
		return;

	MutexLock guard(*lock);
	enabled = false;
	audrvVoiceSetPaused(static_cast<LibnxAudioDriver *>(driver), voiceId, true);
	voiceRunning = false;
}

void NxEmulatorAudio::startVoice()
{
	if (!ready)
		return;

	// Emulation is running: the voice starts as soon as enough is queued (audioCallback())
	MutexLock guard(*lock);
	enabled = true;

	// A changed playback rate (the Audio options) needs the voice made again at the new rate
	if (voiceRate != NxSnesPlaybackRate() && NxSnesPlaybackRate() > 0)
	{
		ready = prepareVoice();
		writtenTotal = playedTotal = 0;
		writeOffset = 0;
	}
}

void NxEmulatorAudio::shutdown()
{
	if (!ready || !driver || !lock)
		return;

	MutexLock guard(*lock);
	audrvVoiceDrop(static_cast<LibnxAudioDriver *>(driver), voiceId);
	ready = false;
	voiceRunning = false;
}

uint32_t NxEmulatorAudio::getUnplayedBuffers() const
{
	const uint64_t queued = (writtenTotal > playedTotal) ? (writtenTotal - playedTotal) : 0;
	return (uint32_t)(queued / CHUNK_FRAMES);
}

// Brings playedTotal up to what audren says it has played. Audio lock held.
void NxEmulatorAudio::applyPlayed()
{
	const u32 count = audrvVoiceGetPlayedSampleCount(static_cast<LibnxAudioDriver *>(driver), voiceId);

	if (resyncPlayed)
	{
		// The count restarts from zero when the voice is made again, and audren shows that a frame later
		lastPlayedCount = count;
		resyncPlayed = false;
		return;
	}

	playedTotal += (u32)(count - lastPlayedCount); // unsigned: wraps correctly
	lastPlayedCount = count;
}

void NxEmulatorAudio::audioCallback()
{
	if (!ready)
		return;

	MutexLock guard(*lock);

	// Drop samples rather than let the core's buffer back up while there is no foreground
	const bool foreground = isForeground();

	if (voiceRunning)
		applyPlayed();

	// audren got past the last frame written (it ran dry before the pause took effect): carry on writing
	// from where it is now, at the next whole chunk
	if (playedTotal > writtenTotal)
	{
		writtenTotal = ((playedTotal + CHUNK_FRAMES - 1) / CHUNK_FRAMES) * CHUNK_FRAMES;
		writeOffset = (uint32_t)(writtenTotal % RING_FRAMES);
	}

	int unplayed = (int)getUnplayedBuffers();
	double rate = RATE_NEUTRAL;

	if (NxSnesTurboMode())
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

		// Only steer while the voice is actually draining the queue
		if (!voiceRunning)
			rateState = RATE_STATE_NEUTRAL;

		if (rateState == RATE_STATE_DRAINING && unplayed <= UNPLAYED_HIGH_RELEASE)
			rateState = RATE_STATE_NEUTRAL;
		else if (rateState == RATE_STATE_FILLING && unplayed >= UNPLAYED_LOW_RELEASE)
			rateState = RATE_STATE_NEUTRAL;

		if (voiceRunning)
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
			// The core mixes interleaved stereo, which is exactly what the voice reads
			S9xMixSamples(reinterpret_cast<unsigned char *>(&ring[writeOffset * 2]), CHUNK_SAMPLES);
			armDCacheFlush(&ring[writeOffset * 2], CHUNK_FRAMES * 2 * sizeof(int16_t));

			writeOffset = (writeOffset + CHUNK_FRAMES) % RING_FRAMES;
			writtenTotal += CHUNK_FRAMES;

			// Initial pre-roll / priming, and restart after the queue ran dry
			if (enabled && !voiceRunning && getUnplayedBuffers() >= UNPLAYED_START_LEVEL)
			{
				audrvVoiceSetPaused(static_cast<LibnxAudioDriver *>(driver), voiceId, false);
				voiceRunning = true;
			}
		}
		else
		{
			// Ring is full (Turbo mode running faster than real-time playback), or nothing is
			// listening. Safely drop excess samples to keep APU emulation moving.
			S9xMixSamples(reinterpret_cast<unsigned char *>(dummy), CHUNK_SAMPLES);
		}
	}
}

void NxEmulatorAudio::onFrame()
{
	if (!ready)
		return;

	LibnxAudioDriver * d = static_cast<LibnxAudioDriver *>(driver);

	if (voiceRunning)
		applyPlayed();

	if (!voiceRunning)
		return;

	if (!isForeground())
	{
		// Lost the foreground - stop driving the voice rather than playing in the background
		audrvVoiceSetPaused(d, voiceId, true);
		voiceRunning = false;
		return;
	}

	const uint64_t queued = (writtenTotal > playedTotal) ? (writtenTotal - playedTotal) : 0;
	if (queued < MIN_QUEUED_FRAMES)
	{
		// Starving - pause outright rather than let audren loop over stale ring content.
		// audioCallback() unpauses it again once UNPLAYED_START_LEVEL is buffered back up.
		audrvVoiceSetPaused(d, voiceId, true);
		voiceRunning = false;
	}
}
