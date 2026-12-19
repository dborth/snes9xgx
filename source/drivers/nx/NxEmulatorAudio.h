/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * NxEmulatorAudio.h
 *
 * EmulatorAudioDriver implementation for the Switch: Snes9x's mixed audio
 * goes into a looping stereo ring buffer played by one audren voice.
 ***************************************************************************/
#pragma once
#include <stdint.h>
#include "../EmulatorAudioDriver.h"

class Mutex;

// Snes9x sample-ready callback trampoline, registered with
// S9xSetSamplesAvailableCallback() which requires a bare C function pointer.
void S9xAudioCallback(void *data);

//! Switch in-game emulator audio path.
//!
//! One looping wave buffer (the ring, interleaved stereo) is played by a stereo audren voice at the
//! SNES core's own playback rate (audren resamples), and audioCallback() writes ahead of the play
//! position in whole chunks. How much is queued is the number of frames written less the number audren
//! reports it has played, so it follows the audio clock, not the CPU's.
//! NxAudioDriver gives this class its renderer, voice and ring memory (attach()) and calls
//! onFrame() from its audio thread once per renderer frame.
//!\ingroup grp_nx
class NxEmulatorAudio : public EmulatorAudioDriver
{
	public:
		NxEmulatorAudio();
		~NxEmulatorAudio() override;

		//! Called by NxAudioDriver before init(): the renderer's driver (an opaque LibnxAudioDriver),
		//! the lock that guards it, the audren voice to use and the page-aligned memory for the ring
		//! (RING_BYTES, in the audio memory pool)
		void attach(void * audrvDriver, Mutex * audrvLock, int voiceId, int16_t * ringMemory);
		void init() override;
		void resetAudio() override;
		//! Pauses the voice, e.g. on leaving emulation for the menu
		void stopAudio();
		//! Emulation is running: the voice may play once enough is queued
		void startVoice();
		//! Releases the voice
		void shutdown();
		//! Called only via the S9xAudioCallback trampoline above.
		void audioCallback();
		//! Audio thread, once per renderer frame (5 ms), with the audio lock held: stops the voice
		//! if the queue is about to run dry, or the foreground has been lost.
		void onFrame();

		// Chosen to match the other backends exactly (512 stereo frames per chunk, 16 chunks of ring
		// capacity) so the dynamic-rate watermarks below carry over unchanged.
		static constexpr uint32_t CHUNK_FRAMES = 512;
		static constexpr uint32_t CHUNK_SAMPLES = CHUNK_FRAMES * 2; // interleaved L+R
		static constexpr uint32_t BUFFERCOUNT = 16;
		static constexpr uint32_t RING_FRAMES = CHUNK_FRAMES * BUFFERCOUNT;
		static constexpr uint32_t RING_BYTES = RING_FRAMES * 2 * sizeof(int16_t);

	private:
		bool prepareVoice();   // audio lock held
		void applyPlayed();    // audio lock held
		uint32_t getUnplayedBuffers() const;

		void * driver = nullptr;
		Mutex * lock = nullptr;
		int voiceId = -1;
		int16_t * ring = nullptr;
		bool ready = false;
		int voiceRate = 0;     // the rate the voice was made at

		// Scratch for S9xMixSamples: interleaved LR PCM, one chunk. dummy[] is where samples get
		// mixed-and-discarded when the ring is full in turbo mode.
		alignas(16) int16_t mixScratch[CHUNK_SAMPLES];
		alignas(16) int16_t dummy[CHUNK_SAMPLES];

		// Same discrete rate-controller states as the other backends, for the same reason
		// (hysteresis compares enums, not floats).
		enum RateState
		{
			RATE_STATE_NEUTRAL,
			RATE_STATE_DRAINING,  // running slow to shrink an over-full queue
			RATE_STATE_FILLING    // running fast to grow an under-full queue
		};

		// All guarded by the audio lock
		uint32_t writeOffset = 0;        // next ring frame to write; always a multiple of CHUNK_FRAMES
		uint64_t writtenTotal = 0;       // frames written since resetAudio()
		uint64_t playedTotal = 0;        // frames audren has played since then
		uint32_t lastPlayedCount = 0;    // audren's own count at the last look
		bool resyncPlayed = true;        // the voice was (re)made: take the next count as the new base
		bool voiceRunning = false;       // the voice is playing (not paused)
		bool enabled = false;            // emulation is running: the voice may run
		bool turboDrop = false;
		RateState rateState = RATE_STATE_NEUTRAL;
};
