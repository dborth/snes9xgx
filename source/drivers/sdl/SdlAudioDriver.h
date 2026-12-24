/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlAudioDriver.h
 ***************************************************************************/
#pragma once
#include <SDL3/SDL.h>
#include "../AudioDriver.h"
#include "../Mutex.h"
#include "../../libgui/GuiSoundOggPlayer.h"
#include "SdlEmulatorAudio.h"

//!SDL3 AudioDriver. One output stream (48 kHz, 16-bit, stereo) is opened on the default playback
//!device, and SDL calls back for more audio whenever it needs it. The callback is the mixer: it adds
//!up to 16 one-shot voices and the OGG stream into the buffer SDL asks for.
//!
//!The one-shot PCM assets are 48 kHz stereo 16-bit big-endian, as the Wii and Wii U play them
//!natively. They are byte-swapped as they are copied into the voice.
//!
//!The emulator core's audio (SdlEmulatorAudio) is a ring that the same mixer drains. The device is opened
//!when the driver is initialized and stays open: the menu and emulator modes only decide what is mixed.
//!
//!The OGG stream is decoded by a GuiSoundOggPlayer on its own thread. Its PCM can be any sample rate
//!and mono or stereo, so it goes through an SDL audio stream that converts it to the output format.
//!
//!If no audio device can be opened (a machine with no sound, a build server), the driver stays
//!inert: every call does nothing and no voice is ever playing.
//!\ingroup grp_sdl
class SdlAudioDriver : public AudioDriver
{
	public:
		SdlAudioDriver();
		~SdlAudioDriver() override;
		void init() override;
		void shutdown() override;
		void startMenuAudio() override;
		void stopMenuAudio() override;
		void startEmulatorAudio() override;
		void stopEmulatorAudio() override;
		EmulatorAudioDriver* getEmulatorAudio() override { return &emulatorAudio; }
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
		void start();
		void stop();
		static const int kVoices = 16;
		static const int kOutputRate = 48000;
		static const int kOutputChannels = 2;
		static const int kMixFrames = 1024;                  //!< frames mixed per pass
		static const int kStreamQueueBytes = 48000 * 4 / 4;  //!< queue about a quarter second of converted stream audio

		struct Voice
		{
			int16_t * pcm = nullptr;     //!< native-endian stereo samples
			size_t capacityFrames = 0;
			int32_t frames = 0;
			int32_t position = 0;        //!< next frame to play
			int volume = 255;
			bool active = false;
			bool paused = false;
		};

		static void SDLCALL MixCallback(void * userdata, SDL_AudioStream * stream, int additionalAmount, int totalAmount);
		void mix(SDL_AudioStream * stream, int bytesWanted);
		void pumpStream();                            // caller holds lock
		void closeStreamConverter();                  // caller holds lock
		static float toGain(int volume) { return (volume < 0 ? 0 : volume > 255 ? 255 : volume) / 255.0f; }

		Mutex lock;
		SDL_AudioStream * output = nullptr;           //!< the device stream; non-null while started
		bool subsystemOpen = false;
		bool started = false;
		Voice voices[kVoices];
		int nextVoice = 0;

		SdlEmulatorAudio emulatorAudio;               //!<the emulator core's audio, mixed in with the rest
		GuiSoundOggPlayer oggPlayer;
		SDL_AudioStream * streamConverter = nullptr;  //!< OGG PCM in, output format out
		bool streamActive = false;                    //!< a stream was started and has not finished or been stopped
		bool streamPaused = false;
		int streamVolume = 255;

		float mixBuffer[kMixFrames * kOutputChannels];
		int16_t streamBuffer[kMixFrames * kOutputChannels];
		int16_t outBuffer[kMixFrames * kOutputChannels];
};
