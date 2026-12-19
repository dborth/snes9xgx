/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxAudioDriver.h
 ***************************************************************************/
#pragma once
#include "NxSwitch.h"
#include "../AudioDriver.h"
#include "../ThreadDriver.h"
#include "NxEmulatorAudio.h"
#include "../../libgui/GuiSoundOggPlayer.h"

//!Switch AudioDriver: libnx audren (audio renderer). 16 one-shot voice slots, each
//!with its own slice of an aligned memory pool, plus one streaming voice fed by a
//!GuiSoundOggPlayer through a small ring of wave buffers. A dedicated thread calls
//!audrvUpdate() once per renderer frame (5 ms) and refills the stream.
//!
//!The one-shot PCM assets are 48 kHz stereo 16-bit big-endian, as the Wii and Wii U
//!play them natively. They are byte-swapped as they are copied into the pool.
//!\ingroup grp_nx
class NxAudioDriver : public AudioDriver
{
	public:
		NxAudioDriver();
		~NxAudioDriver() override;
		void init() override;
		void shutdown() override;

		void startMenuAudio() override;
		void stopMenuAudio() override;
		void startEmulatorAudio() override;
		void stopEmulatorAudio() override;
		NxEmulatorAudio* getEmulatorAudio() override { return emulatorAudio; }

		int32_t playVoice(const uint8_t* data, int32_t length, int volume) override;
		void stopVoice(int32_t voice) override;
		void pauseVoice(int32_t voice) override;
		void resumeVoice(int32_t voice) override;
		bool isVoicePlaying(int32_t voice) override;
		void setVoiceVolume(int32_t voice, int volume) override;

		void playStream(const uint8_t* data, int32_t length, bool loop, int volume) override;
		void stopStream() override;
		void pauseStream() override;
		void resumeStream() override;
		bool isStreamPlaying() override;
		void setStreamVolume(int volume) override;

	private:
		static const int kSfxVoices = 16;
		static const size_t kSfxSlotBytes = 256 * 1024;   //!< longest one-shot, 1.3 s at 48 kHz stereo
		static const int kStreamChunks = 4;
		static const size_t kStreamChunkBytes = 16 * 1024; //!< GuiSoundOggPlayer's buffer size
		static const int kStreamVoice = kSfxVoices;        //!< audren voice index of the stream
		static const int kEmuVoice = kSfxVoices + 1;       //!< audren voice index of the emulator core's audio
		static const size_t kEmuRingBytes = NxEmulatorAudio::RING_BYTES;

		struct SfxSlot
		{
			uint8_t* buffer = nullptr;
			AudioDriverWaveBuf waveBuf = {};
			bool active = false;
			bool paused = false;
			bool focusPaused = false;   //!< held by applyForeground(), not by the app
		};

		void startThread();
		void stopThread();
		static void * AudioThreadEntry(void * arg);
		void audioLoop();
		void fillStream();                         // caller holds lock
		void applyForeground();                    // caller holds lock
		bool setupVoice(int id, int channels, int sampleRate); // caller holds lock; false if audren has no free channels
		static float toGain(int volume) { return (volume < 0 ? 0 : volume > 255 ? 255 : volume) / 255.0f; }

		Mutex lock;
		Thread audioThread;
		LibnxAudioDriver driver = {};
		bool rendererOpen = false;
		bool driverOpen = false;
		int poolId = -1;
		uint8_t* pool = nullptr;
		size_t poolBytes = 0;

		NxEmulatorAudio* emulatorAudio = nullptr;
		SfxSlot sfx[kSfxVoices];
		int nextSlot = 0;

		GuiSoundOggPlayer oggPlayer;
		AudioDriverWaveBuf streamBufs[kStreamChunks] = {};
		uint8_t* streamData[kStreamChunks] = {};
		bool streamActive = false;     //!< a stream was started and has not finished or been stopped
		int streamChannels = 2;
		int streamVolume = 255;
		bool backgrounded = false;       //!< the app is out of the foreground and its voices are held
		bool streamFocusPaused = false;
};
