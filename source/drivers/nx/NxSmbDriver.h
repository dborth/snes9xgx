/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxSmbDriver.h
 *
 * Switch SmbDriver. libsmb2 is a plain client library with no devoptab of its
 * own: it hands back a struct smb2_context* and POSIX-shaped calls.
 * NxSmbDriver registers its own "smb:/" newlib devoptab on top of libsmb2.
 ***************************************************************************/
#pragma once
#include "../SmbDriver.h"

struct smb2_context;

//!Switch SmbDriver built on libsmb2, registering its own smb:/ newlib devoptab.
//!\ingroup grp_nx
class NxSmbDriver : public SmbDriver
{
	public:
		void init() override;
		void shutdown() override;

		SmbConnectResult connect(const SmbShareInfo & info) override;
		void disconnect() override;
		bool isConnected() const override { return ctx != nullptr; }

		const char * getMountPath() const override { return ctx ? "smb:/" : ""; }
		const char * connectResultMessage(SmbConnectResult result) const override;
		const char * getLastError() const override;

		//! The active context, used by the free-function devoptab callbacks
		//! in NxSmbDriver.cpp. Only one NxSmbDriver/mount exists at a time.
		static smb2_context * getContext() { return ctx; }

		bool isNetworkUp() const override;

		//! Brings the console's internet connection up if it isn't already, through a
		//! nifm network request (polled). Blocks, but gives up after a fixed time or
		//! when the cancel check fires. Returns false (with getLastError() set) if the
		//! services are unavailable or no connection came up.
		bool ensureNetworkUp() override;

		void setCancelCheck(SmbCancelCheck check) override { cancelCheck = check; }
		bool supportsCancel() const override { return true; }

	private:
		static smb2_context * ctx;
		SmbShareInfo current = {};
		bool devoptabAdded = false;
		bool networkHeld = false; //!< true while this driver holds a NxNetwork reference
		SmbCancelCheck cancelCheck = nullptr;
};
