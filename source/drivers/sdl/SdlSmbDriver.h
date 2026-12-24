/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlSmbDriver.h
 ***************************************************************************/
#pragma once
#include "../SmbDriver.h"

//!Network shares on Linux are the operating system's job: a share mounted by the desktop or by
//!/etc/fstab is an ordinary folder, and the app reaches it like any other. The consoles need their
//!own SMB client because they have no such thing, and libsmb2 exposes its files through a devoptab
//!prefix that Linux does not have.
//!
//!This driver therefore never connects: connect() reports NetworkUnavailable and getLastError()
//!says why. The network share screen shows that message instead of a prompt that cannot succeed.
//!\ingroup grp_sdl
class SdlSmbDriver : public SmbDriver
{
	public:
		void init() override {}
		void shutdown() override {}
		bool isNetworkUp() const override { return false; }
		bool ensureNetworkUp() override { return false; }
		SmbConnectResult connect(const SmbShareInfo &) override { return SmbConnectResult::NetworkUnavailable; }
		void disconnect() override {}
		bool isConnected() const override { return false; }
		const char * getMountPath() const override { return ""; }
		const char * connectResultMessage(SmbConnectResult result) const override;
		const char * getLastError() const override
		{
			return "Network shares are not built in on Linux. Mount the share in your desktop or with fstab, and open it from a drive.";
		}
};
