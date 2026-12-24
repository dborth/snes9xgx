/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2026
 *
 * SdlScaleFX.cpp
 ***************************************************************************/
#include "SdlScaleFX.h"
#include "SdlVideoDriver.h"

SdlScaleFX::SdlScaleFX()
	: driver(nullptr), targets{}, width(0), height(0)
{
}

SdlScaleFX::~SdlScaleFX()
{
	release();
}

bool SdlScaleFX::run(SdlVideoDriver * videoDriver, const SdlTexture * source)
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
			targets[i] = driver->createRenderTarget(source->width * scale, source->height * scale, i < 2);
			if(!targets[i])
			{
				release();
				return false;
			}
		}

		width = source->width;
		height = source->height;
	}

	driver->runPass(SdlVideoDriver::Pipeline::ScaleFX0, targets[0], source);
	driver->runPass(SdlVideoDriver::Pipeline::ScaleFX1, targets[1], targets[0]);
	driver->runPass(SdlVideoDriver::Pipeline::ScaleFX2, targets[2], targets[1], targets[0]);
	driver->runPass(SdlVideoDriver::Pipeline::ScaleFX3, targets[3], targets[2]);
	driver->runPass(SdlVideoDriver::Pipeline::ScaleFX4, targets[4], targets[3], source);
	return true;
}

void SdlScaleFX::release()
{
	for(int i = 0; i < 5; i++)
	{
		if(targets[i])
			driver->retireTexture(targets[i]);
		targets[i] = nullptr;
	}
	width = height = 0;
}
