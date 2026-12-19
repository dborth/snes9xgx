/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2026
 *
 * NxScaleFX.cpp
 ***************************************************************************/
#include "NxScaleFX.h"
#include "NxVideoDriver.h"

NxScaleFX::NxScaleFX()
	: driver(nullptr), targets{}, width(0), height(0)
{
}

NxScaleFX::~NxScaleFX()
{
	release();
}

bool NxScaleFX::run(NxVideoDriver * videoDriver, const NxTexture * source)
{
	if(!videoDriver || !source)
		return false;

	if(source->width != width || source->height != height)
	{
		release();
		driver = videoDriver;

		for(int i = 0; i < 5; i++)
		{
			const int scale = (i == 4) ? 3 : 1;
			// The metric and strength passes need float precision
			const DkImageFormat format = (i < 2) ? DkImageFormat_RGBA32_Float : DkImageFormat_RGBA8_Unorm;
			targets[i] = driver->createRenderTarget(source->width * scale, source->height * scale, format);
			if(!targets[i])
			{
				release();
				return false;
			}
		}

		width = source->width;
		height = source->height;
	}

	driver->runPass(NxVideoDriver::Pipeline::ScaleFX0, targets[0], source);
	driver->runPass(NxVideoDriver::Pipeline::ScaleFX1, targets[1], targets[0]);
	driver->runPass(NxVideoDriver::Pipeline::ScaleFX2, targets[2], targets[1], targets[0]);
	driver->runPass(NxVideoDriver::Pipeline::ScaleFX3, targets[3], targets[2]);
	driver->runPass(NxVideoDriver::Pipeline::ScaleFX4, targets[4], targets[3], source);
	driver->endPasses();
	return true;
}

void NxScaleFX::release()
{
	for(int i = 0; i < 5; i++)
	{
		if(targets[i])
			driver->retireTexture(targets[i]);
		targets[i] = nullptr;
	}
	width = height = 0;
}
