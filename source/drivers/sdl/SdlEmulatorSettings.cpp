/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * SdlEmulatorSettings.cpp
 *
 * The core's settings that SdlEmulatorAudio needs. Here rather than there because the core's
 * headers cannot be included next to libnx's (their u8..u64 typedefs clash).
 ***************************************************************************/
#include "../../snes9x/snes9x.h"

int SdlSnesPlaybackRate()
{
	return (int)Settings.SoundPlaybackRate;
}

bool SdlSnesTurboMode()
{
	return Settings.TurboMode != 0;
}
