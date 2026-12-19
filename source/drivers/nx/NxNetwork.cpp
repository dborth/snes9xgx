/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxNetwork.cpp
 ***************************************************************************/
#include <switch.h>
#include "NxNetwork.h"

#define NETWORK_BRINGUP_TIMEOUT_MS 15000

static int g_refs = 0;
static bool g_nifmOk = false;
static bool g_socketOk = false;
static NifmRequest g_request;
static bool g_requestOk = false;

bool NxNetwork::acquire()
{
	if(g_refs == 0)
	{
		g_nifmOk = R_SUCCEEDED(nifmInitialize(NifmServiceType_User));
		g_socketOk = g_nifmOk && R_SUCCEEDED(socketInitializeDefault());

		if(!g_socketOk)
		{
			if(g_nifmOk)
				nifmExit();
			g_nifmOk = false;
			return false;
		}
	}
	g_refs++;
	return true;
}

void NxNetwork::release()
{
	if(g_refs == 0)
		return;

	if(--g_refs == 0)
	{
		if(g_requestOk)
		{
			nifmRequestCancel(&g_request);
			nifmRequestClose(&g_request);
			g_requestOk = false;
		}
		if(g_socketOk)
			socketExit();
		if(g_nifmOk)
			nifmExit();
		g_socketOk = g_nifmOk = false;
	}
}

bool NxNetwork::isUp()
{
	if(!g_nifmOk)
		return false;

	NifmInternetConnectionType type;
	u32 strength;
	NifmInternetConnectionStatus status;
	if(R_FAILED(nifmGetInternetConnectionStatus(&type, &strength, &status)))
		return false;

	return status == NifmInternetConnectionStatus_Connected;
}

bool NxNetwork::ensureUp(bool (*cancel)(void))
{
	if(!g_nifmOk)
		return false;

	if(isUp())
		return true;

	// Submit a network request: this is what makes the OS bring the connection up
	if(!g_requestOk)
		g_requestOk = R_SUCCEEDED(nifmCreateRequest(&g_request, true));

	if(!g_requestOk)
		return false;

	if(R_FAILED(nifmRequestSubmit(&g_request)))
		return false;

	for(int waited = 0; waited < NETWORK_BRINGUP_TIMEOUT_MS; waited += 100)
	{
		if(isUp())
			return true;
		if(cancel && cancel())
			return false;
		svcSleepThread(100000000LL);
	}

	return isUp();
}
