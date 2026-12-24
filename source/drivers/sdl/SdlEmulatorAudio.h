/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * SdlEmulatorAudio.h
 *
 * EmulatorAudioDriver implementation for Linux: Snes9x's mixed audio goes into an
 * SDL audio stream that SdlAudioDriver's mixer reads.
 ***************************************************************************/
#pragma once
#include <stdint.h>
#include <SDL3/SDL.h>
#include "../EmulatorAudioDriver.h"
#include "../Mutex.h"

// Snes9x sample-ready callback trampoline, registered with
// S9xSetSamplesAvailableCallback() which requires a bare C function pointer.
void S9xAudioCallback(void *data);

//! Linux in-game emulator audio path.
//!
//! The core mixes at its own playback rate and says when it has samples (audioCallback(), on the
//! emulation thread). They are mixed in whole chunks into an SDL audio stream that converts them to the
//! output's 48 kHz, and SdlAudioDriver's mixer, on SDL's audio thread, takes them out again with
//! mixInto(). Unlike the console backends, which have to work out how much is queued from the
//! samples their hardware says it has played, the queue depth is what the stream says it holds.
//!
//! The emulated frame rate and the output clock never agree exactly, so audioCallback() steers the
//! queue to a safe band by asking the core to run its sample rate up to 0.5% fast or slow
//! (S9xUpdateDynamicRate()): the same state machine, with the same watermarks, as the Wii U and Switch.
//!\ingroup grp_sdl
class SdlEmulatorAudio : public EmulatorAudioDriver
{
	public:
		SdlEmulatorAudio();
		~SdlEmulatorAudio() override;
		void init() override;
		void resetAudio() override;
		//! Emulation is not running (the menu is up): nothing is played, and what was queued is kept
		void stopAudio();
		//! Emulation is running: playback starts as soon as enough is queued (audioCallback())
		void startAudio();
		//! Releases the stream
		void shutdown();
		//! Emulation thread, via the S9xAudioCallback trampoline above
		void audioCallback();

		//! Audio thread: adds up to `frames` queued samples to a stereo (interleaved) float mix buffer, scaled
		//! to +-1.0. Stops playing, and waits for the queue to refill, if it ran dry.
		void mixInto(float * mix, int frames);

		// Chosen to match the other backends exactly (512 stereo frames per chunk) so the dynamic-rate
		// watermarks below carry over unchanged.
		static constexpr uint32_t CHUNK_FRAMES = 512;
		static constexpr uint32_t CHUNK_SAMPLES = CHUNK_FRAMES * 2; // interleaved L+R
	private:
		static constexpr int OUTPUT_RATE = 48000;
		bool prepareStream();                   // lock held
		uint32_t getUnplayedBuffers();          // lock held

		Mutex lock;                             //!< guards everything below: held briefly by the emulation thread and the audio thread
		SDL_AudioStream * stream = nullptr;     //!< the core's rate in, the output's out
		int streamRate = 0;                     //!< the rate the stream was made for
		bool ready = false;
		bool playing = false;                   //!< the mixer is draining the stream
		bool enabled = false;                   //!< emulation is running: playback may run
		bool turboDrop = false;

		// Scratch for S9xMixSamples: interleaved LR PCM, one chunk. dummy[] is where samples get
		// mixed-and-discarded when the queue is full in turbo mode.
		alignas(16) int16_t mixScratch[CHUNK_SAMPLES];
		alignas(16) int16_t dummy[CHUNK_SAMPLES];
		int16_t outScratch[2048 * 2];

		// Same discrete rate-controller states as the other backends, for the same reason
		// (hysteresis compares enums, not floats).
		enum RateState
		{
			RATE_STATE_NEUTRAL,
			RATE_STATE_DRAINING,  // running slow to shrink an over-full queue
			RATE_STATE_FILLING    // running fast to grow an under-full queue
		};
		RateState rateState = RATE_STATE_NEUTRAL;
};
