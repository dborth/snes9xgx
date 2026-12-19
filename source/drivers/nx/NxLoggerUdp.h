/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxLoggerUdp.h
 *
 * Non-blocking UDP log streaming over BSD sockets. The socket service is
 * shared with the SMB driver through NxNetwork's reference count.
 ***************************************************************************/
#pragma once
#include "../Logger.h"
#include <netinet/in.h>

//!Non-blocking UDP log backend over the Switch BSD socket service.
//!\ingroup grp_logging
class NxLoggerUdp : public LoggingDriver
{
	public:
		bool init(const LogConfig & config) override;
		void shutdown() override;
		void write(LogLevel level, const char * line, size_t len) override;
		const char * name() const override { return "UDP"; }
	private:
		int sock = -1;
		bool networkHeld = false;
		struct sockaddr_in serverAddr {};
};
