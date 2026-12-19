/****************************************************************************
 * FCE Ultra GX
 * Daryl Borth 2008-2026
 *
 * NxUpscaleFilters.cpp
 ****************************************************************************/
#include "NxUpscaleFilters.h"

const char* GetUpscaleFilterName (int filterID)
{
	switch(filterID)
	{
		case UPSCALE_NONE: return "None";
		case UPSCALE_SCALEFX: return "ScaleFX";
		case UPSCALE_SHARP_BILINEAR: return "Sharp Bilinear";
		default: return "Unknown";
	}
}
