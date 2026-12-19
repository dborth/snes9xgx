/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxThreadDriver.h
 ***************************************************************************/
#pragma once
#include "../ThreadDriver.h"

//!Switch ThreadDriver, built on libnx's Thread, Mutex and CondVar.
//!\ingroup grp_nx
class NxThreadDriver : public ThreadDriver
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
};
