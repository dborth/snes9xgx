/****************************************************************************
 * FCE Ultra GX
 * Daryl Borth 2008-2026
 *
 * NxUpscaleFilters.h
 *
 * The upscaling filters the Switch build offers. The values match the Wii U build's.
 ****************************************************************************/
#pragma once

enum UpscaleFilter {
	UPSCALE_NONE = 0,
	UPSCALE_SCALEFX,
	UPSCALE_SHARP_BILINEAR,
	NUM_UPSCALE_FILTERS
};

const char* GetUpscaleFilterName (int filterID);
