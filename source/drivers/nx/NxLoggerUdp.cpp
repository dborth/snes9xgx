/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxLoggerUdp.cpp
 ***************************************************************************/
#include "NxLoggerUdp.h"
#include "NxNetwork.h"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>

bool NxLoggerUdp::init(const LogConfig & config)
{
	shutdown();

	if(!NxNetwork::acquire())
		return false;
	networkHeld = true;

	sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (sock < 0)
	{
		shutdown();
		return false;
	}

	if (config.nonBlocking)
	{
		int flags = fcntl(sock, F_GETFL, 0);
		if (flags >= 0)
			fcntl(sock, F_SETFL, flags | O_NONBLOCK);
	}

	memset(&serverAddr, 0, sizeof(serverAddr));
	serverAddr.sin_family = AF_INET;
	serverAddr.sin_port = htons(config.targetPort);
	if (inet_pton(AF_INET, config.targetIp, &serverAddr.sin_addr) != 1)
	{
		// Malformed targetIp: fail activation rather than send to 0.0.0.0
		shutdown();
		return false;
	}

	return true;
}

void NxLoggerUdp::shutdown()
{
	if (sock >= 0)
	{
		close(sock);
		sock = -1;
	}
	if (networkHeld)
	{
		NxNetwork::release();
		networkHeld = false;
	}
}

void NxLoggerUdp::write(LogLevel /*level*/, const char * line, size_t len)
{
	if (sock < 0)
		return;

	// Best-effort: a dropped packet must never stall the calling thread
	sendto(sock, line, len, 0, (struct sockaddr *)&serverAddr, sizeof(serverAddr));
}
