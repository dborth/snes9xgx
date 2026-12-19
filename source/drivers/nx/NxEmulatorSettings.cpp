/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * NxEmulatorSettings.cpp
 *
 * The core's settings that NxEmulatorAudio needs. Here rather than there because the core's
 * headers cannot be included next to libnx's (their u8..u64 typedefs clash).
 ***************************************************************************/
#include "../../snes9x/snes9x.h"

int NxSnesPlaybackRate()
{
	return (int)Settings.SoundPlaybackRate;
}

bool NxSnesTurboMode()
{
	return Settings.TurboMode != 0;
}
