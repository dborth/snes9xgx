/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlThreadDriver.h
 ***************************************************************************/
#pragma once
#include "../ThreadDriver.h"

//!Linux ThreadDriver: POSIX threads, mutexes and condition variables.
//!
//!Priorities are advisory: an unprivileged process cannot raise a thread above normal on Linux
//!(that needs real-time scheduling rights), so every thread runs at the default priority.
//!Stacks are never smaller than 256 KB, since the sizes the console builds ask for are tuned to
//!their own libc and are too small for glibc.
//!
//!suspendThread() and resumeThread() stop and start a thread with a signal (SIGUSR2): the target
//!parks itself in the handler until resumed.
//!\ingroup grp_sdl
class SdlThreadDriver : public ThreadDriver
{
	public:
		void init() override;
		void shutdown() override;
		bool createThread(ThreadEntry entry, void * arg, uint32_t stackSize, ThreadPriority priority, void ** outHandle) override;
		void joinThread(void * thread) override;
		bool joinThreadTimeout(void * thread, uint32_t timeoutMs) override;
		void cancelThread(void * thread) override;
		void suspendThread(void * thread) override;
		void resumeThread(void * thread) override;
		bool isThreadSuspended(void * thread) override;
		void * createMutex() override;
		void destroyMutex(void * mutex) override;
		void lockMutex(void * mutex) override;
		void unlockMutex(void * mutex) override;
		void * createCond() override;
		void destroyCond(void * cond) override;
		void waitCond(void * cond, void * mutex) override;
		void signalCond(void * cond) override;
		void sleepMilliseconds(uint32_t ms) override;
		uintptr_t getCurrentThreadId() override;
	private:
		bool handlerInstalled = false;
};
