/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlLoggerStderr.cpp
 ***************************************************************************/
#include <stdio.h>
#include "SdlLoggerStderr.h"

bool SdlLoggerStderr::init(const LogConfig &) { return true; }
void SdlLoggerStderr::shutdown() { }

void SdlLoggerStderr::write(LogLevel, const char * line, size_t len)
{
	fwrite(line, 1, len, stderr);
}
