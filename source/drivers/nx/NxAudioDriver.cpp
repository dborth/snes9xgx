/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxAudioDriver.cpp
 ***************************************************************************/
#include <malloc.h>
#include <string.h>
#include <unistd.h>
#include "NxAudioDriver.h"
#include "../Platform.h"

#define NX_AUDIO_THREAD_STACKSIZE (64 * 1024)

NxAudioDriver::NxAudioDriver()
{
	emulatorAudio = new NxEmulatorAudio();
}

NxAudioDriver::~NxAudioDriver()
{
	delete emulatorAudio;
}

bool NxAudioDriver::setupVoice(int id, int channels, int sampleRate)
{
	// audrvVoiceInit resets the voice, so the destination and mix levels are set again after it
	if(!audrvVoiceInit(&driver, id, channels, PcmFormat_Int16, sampleRate))
		return false;
	audrvVoiceSetDestinationMix(&driver, id, AUDREN_FINAL_MIX_ID);

	if(channels == 2)
	{
		audrvVoiceSetMixFactor(&driver, id, 1.0f, 0, 0);
		audrvVoiceSetMixFactor(&driver, id, 0.0f, 0, 1);
		audrvVoiceSetMixFactor(&driver, id, 0.0f, 1, 0);
		audrvVoiceSetMixFactor(&driver, id, 1.0f, 1, 1);
	}
	else
	{
		// Mono: centered on both outputs
		audrvVoiceSetMixFactor(&driver, id, 1.0f, 0, 0);
		audrvVoiceSetMixFactor(&driver, id, 1.0f, 0, 1);
	}
	return true;
}

void NxAudioDriver::init()
{
	static const AudioRendererConfig config =
	{
		.output_rate     = AudioRendererOutputRate_48kHz,
		// audren hands out one channel per entry here and a stereo voice takes two
		.num_voices      = (kSfxVoices + 2) * 2,
		.num_effects     = 0,
		.num_sinks       = 1,
		.num_mix_objs    = 1,
		.num_mix_buffers = 2,
	};

	if(R_FAILED(audrenInitialize(&config)))
		return; // every call below checks driverOpen and does nothing
	rendererOpen = true;

	if(R_FAILED(audrvCreate(&driver, &config, 2)))
		return;
	driverOpen = true;

	// One pool for every sample buffer: whole pages, page aligned
	poolBytes = (size_t)kSfxVoices * kSfxSlotBytes + (size_t)kStreamChunks * kStreamChunkBytes + kEmuRingBytes;
	poolBytes = (poolBytes + AUDREN_MEMPOOL_ALIGNMENT - 1) & ~((size_t)AUDREN_MEMPOOL_ALIGNMENT - 1);
	pool = static_cast<uint8_t*>(memalign(AUDREN_MEMPOOL_ALIGNMENT, poolBytes));
	if(!pool)
		return;
	memset(pool, 0, poolBytes);
	armDCacheFlush(pool, poolBytes);

	poolId = audrvMemPoolAdd(&driver, pool, poolBytes);
	audrvMemPoolAttach(&driver, poolId);

	for(int i = 0; i < kSfxVoices; i++)
		sfx[i].buffer = pool + (size_t)i * kSfxSlotBytes;

	uint8_t* streamBase = pool + (size_t)kSfxVoices * kSfxSlotBytes;
	for(int i = 0; i < kStreamChunks; i++)
		streamData[i] = streamBase + (size_t)i * kStreamChunkBytes;

	static const uint8_t sinkChannels[] = { 0, 1 };
	audrvDeviceSinkAdd(&driver, AUDREN_DEFAULT_DEVICE_NAME, 2, sinkChannels);

	audrenStartAudioRenderer();

	// The emulator core's ring comes after the stream chunks
	emulatorAudio->attach(&driver, &lock, kEmuVoice, reinterpret_cast<int16_t*>(streamBase + (size_t)kStreamChunks * kStreamChunkBytes));
	emulatorAudio->init();

	startThread();
}

void NxAudioDriver::startThread()
{
	if(!driverOpen || audioThread.isRunning())
		return;

	audioThread.start(AudioThreadEntry, this, NX_AUDIO_THREAD_STACKSIZE, ThreadPriority::High);
}

void NxAudioDriver::stopThread()
{
	if(audioThread.isRunning())
	{
		audioThread.requestStop();
		audioThread.join();
	}
}

void NxAudioDriver::shutdown()
{
	stopStream();
	stopEmulatorAudio();
	stopThread();
	emulatorAudio->shutdown();

	if(driverOpen)
	{
		for(int i = 0; i <= kSfxVoices; i++)
			if(driver.in_voices[i].is_used)
				audrvVoiceDrop(&driver, i);
		audrvUpdate(&driver);

		if(poolId >= 0)
		{
			audrvMemPoolDetach(&driver, poolId);
			audrvMemPoolRemove(&driver, poolId);
			audrvUpdate(&driver);
			poolId = -1;
		}

		audrvClose(&driver);
		driverOpen = false;
	}

	if(rendererOpen)
	{
		audrenStopAudioRenderer();
		audrenExit();
		rendererOpen = false;
	}

	free(pool);
	pool = nullptr;
}

void * NxAudioDriver::AudioThreadEntry(void * arg)
{
	static_cast<NxAudioDriver*>(arg)->audioLoop();
	return nullptr;
}

void NxAudioDriver::audioLoop()
{
	while(!audioThread.stopRequested())
	{
		{
			MutexLock guard(lock);
			applyForeground();
			fillStream();
			emulatorAudio->onFrame();
			audrvUpdate(&driver);
		}

		// One renderer frame, 5 ms
		audrenWaitFrame();
	}
}

// The app is not suspended when it loses the foreground (see NxPlatform::init), so audren would go on
// playing the menu's sounds and music behind the HOME menu. They are held while it is away, every frame so
// that a voice started meanwhile is held too, and let go again on the way back. A voice or the stream that
// the app itself paused stays paused. The caller holds lock.
void NxAudioDriver::applyForeground()
{
	if(platform->getStatus() != Status::Running)
	{
		backgrounded = true;

		for(int i = 0; i < kSfxVoices; i++)
		{
			if(sfx[i].active && !sfx[i].paused)
			{
				audrvVoiceSetPaused(&driver, i, true);
				sfx[i].focusPaused = true;
			}
		}

		if(streamActive && !oggPlayer.isPaused())
		{
			audrvVoiceSetPaused(&driver, kStreamVoice, true);
			streamFocusPaused = true;
		}
		return;
	}

	if(!backgrounded)
		return;
	backgrounded = false;

	for(int i = 0; i < kSfxVoices; i++)
	{
		if(sfx[i].focusPaused)
		{
			sfx[i].focusPaused = false;
			if(sfx[i].active && !sfx[i].paused)
				audrvVoiceSetPaused(&driver, i, false);
		}
	}

	if(streamFocusPaused)
	{
		streamFocusPaused = false;
		if(streamActive && !oggPlayer.isPaused())
			audrvVoiceSetPaused(&driver, kStreamVoice, false);
	}
}

/****************************************************************************
 * One-shot voices
 ***************************************************************************/
int32_t NxAudioDriver::playVoice(const uint8_t* data, int32_t length, int volume)
{
	if(!driverOpen || !data || length < 4 || (size_t)length > kSfxSlotBytes)
		return -1;

	MutexLock guard(lock);

	// Round robin, like the other backends: the oldest voice is stolen when all are busy
	const int id = nextSlot;
	nextSlot = (nextSlot + 1) % kSfxVoices;
	SfxSlot& slot = sfx[id];

	audrvVoiceStop(&driver, id);
	if(!setupVoice(id, 2, 48000))
	{
		slot.active = false;
		return -1;
	}

	// The assets are big-endian 16-bit samples; audren wants little-endian
	const int32_t samples = length / 2;
	int16_t* dst = reinterpret_cast<int16_t*>(slot.buffer);
	for(int32_t i = 0; i < samples; i++)
		dst[i] = (int16_t)(((uint16_t)data[i * 2] << 8) | data[i * 2 + 1]);
	armDCacheFlush(slot.buffer, (size_t)samples * 2);

	memset(&slot.waveBuf, 0, sizeof(slot.waveBuf));
	slot.waveBuf.data_raw = slot.buffer;
	slot.waveBuf.size = (u64)samples * 2;
	slot.waveBuf.start_sample_offset = 0;
	slot.waveBuf.end_sample_offset = samples / 2; // frames: two samples each
	slot.waveBuf.is_looping = false;

	audrvVoiceSetVolume(&driver, id, toGain(volume));
	audrvVoiceAddWaveBuf(&driver, id, &slot.waveBuf);
	audrvVoiceStart(&driver, id);

	slot.active = true;
	slot.paused = false;
	return id;
}

void NxAudioDriver::stopVoice(int32_t voice)
{
	if(!driverOpen || voice < 0 || voice >= kSfxVoices)
		return;

	MutexLock guard(lock);
	audrvVoiceStop(&driver, voice);
	sfx[voice].active = false;
	sfx[voice].paused = false;
}

void NxAudioDriver::pauseVoice(int32_t voice)
{
	if(!driverOpen || voice < 0 || voice >= kSfxVoices)
		return;

	MutexLock guard(lock);
	audrvVoiceSetPaused(&driver, voice, true);
	sfx[voice].paused = true;
}

void NxAudioDriver::resumeVoice(int32_t voice)
{
	if(!driverOpen || voice < 0 || voice >= kSfxVoices)
		return;

	MutexLock guard(lock);
	audrvVoiceSetPaused(&driver, voice, false);
	sfx[voice].paused = false;
}

bool NxAudioDriver::isVoicePlaying(int32_t voice)
{
	if(!driverOpen || voice < 0 || voice >= kSfxVoices)
		return false;

	MutexLock guard(lock);
	const SfxSlot& slot = sfx[voice];
	if(!slot.active || slot.paused)
		return false;

	const AudioDriverWaveBufState state = slot.waveBuf.state;
	return state == AudioDriverWaveBufState_Waiting || state == AudioDriverWaveBufState_Queued || state == AudioDriverWaveBufState_Playing;
}

void NxAudioDriver::setVoiceVolume(int32_t voice, int volume)
{
	if(!driverOpen || voice < 0 || voice >= kSfxVoices)
		return;

	MutexLock guard(lock);
	audrvVoiceSetVolume(&driver, voice, toGain(volume));
}

/****************************************************************************
 * Stream
 ***************************************************************************/
// Moves decoded PCM from the OGG player into any wave buffer audren has finished with.
// The caller holds lock.
void NxAudioDriver::fillStream()
{
	if(!streamActive)
		return;

	for(int i = 0; i < kStreamChunks; i++)
	{
		AudioDriverWaveBuf& wb = streamBufs[i];
		if(wb.state != AudioDriverWaveBufState_Free && wb.state != AudioDriverWaveBufState_Done)
			continue;

		if(oggPlayer.isPaused())
			break;

		int32_t size = 0;
		const uint8_t* pcm = oggPlayer.getReadyBuffer(&size);
		if(!pcm || size <= 0)
			break;

		if((size_t)size > kStreamChunkBytes)
			size = (int32_t)kStreamChunkBytes;

		memcpy(streamData[i], pcm, (size_t)size);
		oggPlayer.consumeBuffer();
		armDCacheFlush(streamData[i], (size_t)size);

		memset(&wb, 0, sizeof(wb));
		wb.data_raw = streamData[i];
		wb.size = (u64)size;
		wb.start_sample_offset = 0;
		wb.end_sample_offset = size / (2 * streamChannels);
		wb.is_looping = false;
		audrvVoiceAddWaveBuf(&driver, kStreamVoice, &wb);
	}

	// A non-looping stream has finished once the decoder stopped and every chunk has played out
	if(!oggPlayer.isPlaying())
	{
		bool pending = false;
		for(int i = 0; i < kStreamChunks; i++)
		{
			const AudioDriverWaveBufState state = streamBufs[i].state;
			if(state == AudioDriverWaveBufState_Waiting || state == AudioDriverWaveBufState_Queued || state == AudioDriverWaveBufState_Playing)
				pending = true;
		}
		int32_t unusedSize = 0;
		if(!pending && oggPlayer.getReadyBuffer(&unusedSize) == nullptr)
		{
			audrvVoiceStop(&driver, kStreamVoice);
			streamActive = false;
		}
	}
}

void NxAudioDriver::playStream(const uint8_t* data, int32_t length, bool loop, int volume)
{
	if(!driverOpen)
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

	MutexLock guard(lock);

	streamChannels = (oggPlayer.getChannels() == 2) ? 2 : 1;
	memset(streamBufs, 0, sizeof(streamBufs));
	if(!setupVoice(kStreamVoice, streamChannels, oggPlayer.getSampleRate()))
	{
		oggPlayer.stop();
		return;
	}
	audrvVoiceSetVolume(&driver, kStreamVoice, toGain(streamVolume));
	audrvVoiceStart(&driver, kStreamVoice);
	streamActive = true;

	fillStream();
}

void NxAudioDriver::stopStream()
{
	if(!driverOpen)
		return;

	// Decoder first, outside the lock: it joins a thread that never takes it, but this keeps the order obvious
	oggPlayer.stop();

	MutexLock guard(lock);
	if(streamActive || streamBufs[0].state != AudioDriverWaveBufState_Free)
	{
		audrvVoiceStop(&driver, kStreamVoice);
		streamActive = false;
	}
}

void NxAudioDriver::pauseStream()
{
	if(!driverOpen)
		return;

	oggPlayer.pause(true);
	MutexLock guard(lock);
	audrvVoiceSetPaused(&driver, kStreamVoice, true);
}

void NxAudioDriver::resumeStream()
{
	if(!driverOpen)
		return;

	oggPlayer.pause(false);
	MutexLock guard(lock);
	audrvVoiceSetPaused(&driver, kStreamVoice, false);
}

bool NxAudioDriver::isStreamPlaying()
{
	return oggPlayer.isPlaying();
}

void NxAudioDriver::setStreamVolume(int volume)
{
	if(!driverOpen)
		return;

	MutexLock guard(lock);
	streamVolume = volume;
	audrvVoiceSetVolume(&driver, kStreamVoice, toGain(volume));
}

/****************************************************************************
 * Menu and emulator audio modes
 ***************************************************************************/
void NxAudioDriver::startMenuAudio()
{
	// The audio thread runs all the time: menu sounds start when something plays them
}

void NxAudioDriver::stopMenuAudio()
{
	stopStream();
	for(int i = 0; i < kSfxVoices; i++)
		stopVoice(i);
}

void NxAudioDriver::startEmulatorAudio()
{
	emulatorAudio->startVoice();
}

void NxAudioDriver::stopEmulatorAudio()
{
	emulatorAudio->stopAudio();
}
