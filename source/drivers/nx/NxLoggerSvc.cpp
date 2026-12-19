/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxLoggerSvc.cpp
 ***************************************************************************/
#include "NxSwitch.h"
#include "NxLoggerSvc.h"

bool NxLoggerSvc::init(const LogConfig &) { return true; }
void NxLoggerSvc::shutdown() { }

void NxLoggerSvc::write(LogLevel, const char * line, size_t len)
{
	svcOutputDebugString(line, len);
}
