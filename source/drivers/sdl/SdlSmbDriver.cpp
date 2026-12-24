/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlSmbDriver.cpp
 ***************************************************************************/
#include "SdlSmbDriver.h"

const char * SdlSmbDriver::connectResultMessage(SmbConnectResult result) const
{
	switch(result)
	{
		case SmbConnectResult::Success:            return "Connected.";
		case SmbConnectResult::InvalidSettings:    return "Host and share must be filled in.";
		case SmbConnectResult::NetworkUnavailable: return "Network shares are not available on Linux.";
		case SmbConnectResult::ConnectFailed:      return "Unable to connect to the share.";
		case SmbConnectResult::TimedOut:           return "The server did not answer.";
		case SmbConnectResult::Cancelled:          return "";
	}
	return "Unable to connect to the share.";
}
