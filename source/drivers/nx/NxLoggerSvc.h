/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxLoggerSvc.h
 ***************************************************************************/
#pragma once
#include "../Logger.h"

//!Log backend writing to the kernel debug output (svcOutputDebugString), the Switch
//!equivalent of OSReport / SYS_Report. Fills the LOGGER_OSREPORT slot.
//!\ingroup grp_logging
class NxLoggerSvc : public LoggingDriver
{
	public:
		bool init(const LogConfig & config) override;
		void shutdown() override;
		void write(LogLevel level, const char * line, size_t len) override;
		const char * name() const override { return "SvcOutput"; }
};
