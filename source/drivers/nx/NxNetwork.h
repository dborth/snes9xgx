/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxNetwork.h
 *
 * Reference-counted network stack bring-up shared by the SMB driver and the
 * UDP log backend. Same role as WiiNetwork on the Wii.
 ***************************************************************************/
#pragma once

//!Switch network stack (nifm + BSD sockets), reference counted so the SMB driver
//!and the UDP logger can each acquire it independently.
//!\ingroup grp_nx
class NxNetwork
{
	public:
		//!Initializes nifm and the socket service the first time it is called.
		//!Each successful acquire() must be paired with one release().
		//!\return false if the services could not be started
		static bool acquire();
		//!Drops one reference; the services are shut down when the last one goes.
		static void release();
		//!Non-blocking: true if the console reports a working internet connection.
		static bool isUp();
		//!Asks the system to bring a connection up and waits for it (bounded).
		//!Requires acquire() first.
		//!\param cancel optional; polled while waiting, the wait ends as soon as it returns true
		//!\return true once the console is connected
		static bool ensureUp(bool (*cancel)(void) = nullptr);
};
