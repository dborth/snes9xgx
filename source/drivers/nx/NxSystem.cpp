/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2026
 *
 * NxSystem.cpp
 ***************************************************************************/
#include "NxSwitch.h"
#include "NxSystem.h"

int NxGetSystemLanguage()
{
	if(R_FAILED(setInitialize()))
		return -1;

	int language = -1;
	u64 code = 0;
	SetLanguage lang;
	if(R_SUCCEEDED(setGetSystemLanguage(&code)) && R_SUCCEEDED(setMakeLanguage(code, &lang)))
		language = (int)lang;

	setExit();
	return language;
}
