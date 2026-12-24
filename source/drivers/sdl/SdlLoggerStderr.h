/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlLoggerStderr.h
 ***************************************************************************/
#pragma once
#include "../Logger.h"

//!Console log backend: standard error. It is the Linux counterpart of OSReport, so a build run
//!from a terminal, or under Steam with its log capture, gets the log with no configuration.
//!\ingroup grp_logging
class SdlLoggerStderr : public LoggingDriver
{
	public:
		bool init(const LogConfig & config) override;
		void shutdown() override;
		void write(LogLevel level, const char * line, size_t len) override;
		const char * name() const override { return "Stderr"; }
};
