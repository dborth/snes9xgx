/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlAudioDriver.cpp
 ***************************************************************************/
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "SdlAudioDriver.h"

SdlAudioDriver::SdlAudioDriver() {}

SdlAudioDriver::~SdlAudioDriver()
{
	shutdown();
}

void SdlAudioDriver::init()
{
	subsystemOpen = SDL_InitSubSystem(SDL_INIT_AUDIO);
	emulatorAudio.init();
	// The device stays open for the life of the app
	start();
}

void SdlAudioDriver::startMenuAudio()
{
	// The mixer runs all the time: menu sounds start when something plays them
}

void SdlAudioDriver::stopMenuAudio()
{
	stopStream();
	for(int i = 0; i < kVoices; i++)
		stopVoice(i);
}

void SdlAudioDriver::startEmulatorAudio()
{
	emulatorAudio.startAudio();
}

void SdlAudioDriver::stopEmulatorAudio()
{
	emulatorAudio.stopAudio();
}

void SdlAudioDriver::start()
{
	if(!subsystemOpen || started)
		return;

	SDL_AudioSpec spec = {};
	spec.format = SDL_AUDIO_S16;
	spec.channels = kOutputChannels;
	spec.freq = kOutputRate;

	SDL_AudioStream * s = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, MixCallback, this);
	if(!s)
		return; // no audio device: stay inert

	{
		MutexLock guard(lock);
		output = s;
		started = true;
	}
	SDL_ResumeAudioStreamDevice(s);
}

void SdlAudioDriver::stop()
{
	if(!started)
		return;

	// Destroying the stream closes the device and waits for a callback in progress to return, so
	// the pointer is cleared first, under the lock the callback takes
	SDL_AudioStream * s;
	{
		MutexLock guard(lock);
		s = output;
		output = nullptr;
		started = false;
	}
	if(s)
		SDL_DestroyAudioStream(s);
}

void SdlAudioDriver::shutdown()
{
	stop();
	emulatorAudio.shutdown();
	oggPlayer.stop();
	{
		MutexLock guard(lock);
		closeStreamConverter();
		streamActive = false;
		for(int i = 0; i < kVoices; i++)
		{
			free(voices[i].pcm);
			voices[i] = Voice();
		}
	}
	if(subsystemOpen)
	{
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
		subsystemOpen = false;
	}
}

/****************************************************************************
 * Mixer
 ***************************************************************************/
void SDLCALL SdlAudioDriver::MixCallback(void * userdata, SDL_AudioStream * stream, int additionalAmount, int)
{
	if(additionalAmount > 0)
		static_cast<SdlAudioDriver *>(userdata)->mix(stream, additionalAmount);
}

void SdlAudioDriver::mix(SDL_AudioStream * stream, int bytesWanted)
{
	const int frameBytes = (int)sizeof(int16_t) * kOutputChannels;
	int framesLeft = bytesWanted / frameBytes;

	while(framesLeft > 0)
	{
		const int frames = framesLeft < kMixFrames ? framesLeft : kMixFrames;
		const int samples = frames * kOutputChannels;
		memset(mixBuffer, 0, sizeof(float) * samples);

		// The emulator core's audio has its own lock
		emulatorAudio.mixInto(mixBuffer, frames);

		{
			MutexLock guard(lock);

			for(int v = 0; v < kVoices; v++)
			{
				Voice & voice = voices[v];
				if(!voice.active || voice.paused)
					continue;
				const float gain = toGain(voice.volume) * (1.0f / 32768.0f);
				int32_t n = voice.frames - voice.position;
				if(n > frames)
					n = frames;
				const int16_t * src = voice.pcm + (size_t)voice.position * kOutputChannels;
				for(int i = 0; i < n * kOutputChannels; i++)
					mixBuffer[i] += src[i] * gain;
				voice.position += n;
				if(voice.position >= voice.frames)
					voice.active = false;
			}

			if(streamActive && !streamPaused && streamConverter)
			{
				pumpStream();
				const int got = SDL_GetAudioStreamData(streamConverter, streamBuffer, frames * frameBytes);
				const float gain = toGain(streamVolume) * (1.0f / 32768.0f);
				for(int i = 0; i < got / (int)sizeof(int16_t); i++)
					mixBuffer[i] += streamBuffer[i] * gain;

				// A stream that is not looping is over once the decoder has stopped and every
				// sample it made has been played
				int32_t unusedSize = 0;
				if(!oggPlayer.isPlaying() && oggPlayer.getReadyBuffer(&unusedSize) == nullptr && SDL_GetAudioStreamAvailable(streamConverter) <= 0 && SDL_GetAudioStreamQueued(streamConverter) <= 0)
					streamActive = false;
			}
		}

		for(int i = 0; i < samples; i++)
		{
			float s = mixBuffer[i] * 32768.0f;
			outBuffer[i] = (int16_t)(s > 32767.0f ? 32767 : (s < -32768.0f ? -32768 : s));
		}
		SDL_PutAudioStreamData(stream, outBuffer, frames * frameBytes);
		framesLeft -= frames;
	}
}

// Moves decoded PCM from the OGG player into the converter, as much as it has room for. The caller holds lock.
void SdlAudioDriver::pumpStream()
{
	while(SDL_GetAudioStreamQueued(streamConverter) + SDL_GetAudioStreamAvailable(streamConverter) < kStreamQueueBytes)
	{
		int32_t size = 0;
		const uint8_t * pcm = oggPlayer.getReadyBuffer(&size);
		if(!pcm || size <= 0)
			break;
		SDL_PutAudioStreamData(streamConverter, pcm, size);
		oggPlayer.consumeBuffer();
	}
}

void SdlAudioDriver::closeStreamConverter()
{
	if(streamConverter)
	{
		SDL_DestroyAudioStream(streamConverter);
		streamConverter = nullptr;
	}
}

/****************************************************************************
 * One-shot voices
 ***************************************************************************/
int32_t SdlAudioDriver::playVoice(const uint8_t* data, int32_t length, int volume)
{
	if(!started || !data || length < 4)
		return -1;

	const int32_t frames = length / (2 * kOutputChannels);
	if(frames <= 0)
		return -1;

	MutexLock guard(lock);

	// Round robin, like the other backends: the oldest voice is stolen when all are busy
	const int id = nextVoice;
	nextVoice = (nextVoice + 1) % kVoices;
	Voice & voice = voices[id];

	voice.active = false; // the mixer skips it while it is rewritten
	if(voice.capacityFrames < (size_t)frames)
	{
		int16_t * grown = static_cast<int16_t *>(realloc(voice.pcm, (size_t)frames * kOutputChannels * sizeof(int16_t)));
		if(!grown)
			return -1;
		voice.pcm = grown;
		voice.capacityFrames = (size_t)frames;
	}

	// The assets are big-endian 16-bit samples
	const int32_t samples = frames * kOutputChannels;
	for(int32_t i = 0; i < samples; i++)
		voice.pcm[i] = (int16_t)(((uint16_t)data[i * 2] << 8) | data[i * 2 + 1]);

	voice.frames = frames;
	voice.position = 0;
	voice.volume = volume;
	voice.paused = false;
	voice.active = true;
	return id;
}

void SdlAudioDriver::stopVoice(int32_t voice)
{
	if(voice < 0 || voice >= kVoices)
		return;
	MutexLock guard(lock);
	voices[voice].active = false;
	voices[voice].paused = false;
}

void SdlAudioDriver::pauseVoice(int32_t voice)
{
	if(voice < 0 || voice >= kVoices)
		return;
	MutexLock guard(lock);
	voices[voice].paused = true;
}

void SdlAudioDriver::resumeVoice(int32_t voice)
{
	if(voice < 0 || voice >= kVoices)
		return;
	MutexLock guard(lock);
	voices[voice].paused = false;
}

bool SdlAudioDriver::isVoicePlaying(int32_t voice)
{
	if(voice < 0 || voice >= kVoices)
		return false;
	MutexLock guard(lock);
	return voices[voice].active && !voices[voice].paused;
}

void SdlAudioDriver::setVoiceVolume(int32_t voice, int volume)
{
	if(voice < 0 || voice >= kVoices)
		return;
	MutexLock guard(lock);
	voices[voice].volume = volume;
}

/****************************************************************************
 * Stream
 ***************************************************************************/
void SdlAudioDriver::playStream(const uint8_t* data, int32_t length, bool loop, int volume)
{
	if(!started)
		return;

	stopStream();
	{
		MutexLock guard(lock);
		streamVolume = volume;
	}
	if(!oggPlayer.play(data, length, 0, loop))
		return;

	// Wait briefly for the decoder's first buffer: it tells us nothing is wrong, and
	// the sample rate and channel count are valid once it exists
	int32_t size = 0;
	for(int waited = 0; waited < 2000 && oggPlayer.isPlaying() && !oggPlayer.getReadyBuffer(&size); waited++)
		usleep(1000);
	if(!oggPlayer.getReadyBuffer(&size))
	{
		oggPlayer.stop();
		return;
	}

	SDL_AudioSpec source = {};
	source.format = SDL_AUDIO_S16;
	source.channels = (oggPlayer.getChannels() == 2) ? 2 : 1;
	source.freq = oggPlayer.getSampleRate();
	SDL_AudioSpec target = {};
	target.format = SDL_AUDIO_S16;
	target.channels = kOutputChannels;
	target.freq = kOutputRate;

	SDL_AudioStream * converter = SDL_CreateAudioStream(&source, &target);
	if(!converter)
	{
		oggPlayer.stop();
		return;
	}

	MutexLock guard(lock);
	closeStreamConverter();
	streamConverter = converter;
	streamPaused = false;
	streamActive = true;
	pumpStream();
}

void SdlAudioDriver::stopStream()
{
	if(!started)
		return;

	// Decoder first, outside the lock: it joins a thread that never takes it, but this keeps the order obvious
	oggPlayer.stop();
	MutexLock guard(lock);
	closeStreamConverter();
	streamActive = false;
	streamPaused = false;
}

void SdlAudioDriver::pauseStream()
{
	if(!started)
		return;
	oggPlayer.pause(true);
	MutexLock guard(lock);
	streamPaused = true;
}

void SdlAudioDriver::resumeStream()
{
	if(!started)
		return;
	oggPlayer.pause(false);
	MutexLock guard(lock);
	streamPaused = false;
}

bool SdlAudioDriver::isStreamPlaying()
{
	return oggPlayer.isPlaying();
}

void SdlAudioDriver::setStreamVolume(int volume)
{
	if(!started)
		return;
	MutexLock guard(lock);
	streamVolume = volume;
}
