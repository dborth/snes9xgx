/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxThreadDriver.cpp
 *
 * Wraps libnx Thread, Mutex and CondVar
 ***************************************************************************/
#include "NxSwitch.h"
#include <new>

#include "NxThreadDriver.h"

namespace
{
	struct NxThreadHandle
	{
		LibnxThread thread;
		ThreadEntry entry = nullptr;
		void * arg = nullptr;
		bool suspended = false;
	};

	void NxThreadTrampoline(void * param)
	{
		NxThreadHandle * handle = static_cast<NxThreadHandle *>(param);
		handle->entry(handle->arg);
	}

	// libnx priorities run 0x00 (most urgent) to 0x3F, the main thread sits at 0x2C
	int MapNxPriority(ThreadPriority priority)
	{
		switch (priority)
		{
			case ThreadPriority::Idle:         return 0x3B;
			case ThreadPriority::Low:          return 0x30;
			case ThreadPriority::Normal:       return 0x2C;
			case ThreadPriority::High:         return 0x28;
			case ThreadPriority::TimeCritical: return 0x24;
			default:                           return 0x2C;
		}
	}
}

void NxThreadDriver::init()
{
}

void NxThreadDriver::shutdown()
{
}

bool NxThreadDriver::createThread(ThreadEntry entry, void * arg, uint32_t stackSize, ThreadPriority priority, void ** outHandle)
{
	NxThreadHandle * handle = new (std::nothrow) NxThreadHandle();
	if(!handle)
		return false;

	handle->entry = entry;
	handle->arg = arg;

	// libnx maps the stack itself when given none, but it must be a whole number of pages
	const uint32_t alignedStackSize = (stackSize + 0xFFF) & ~0xFFFu;

	if(R_FAILED(threadCreate(&handle->thread, NxThreadTrampoline, handle, nullptr, alignedStackSize, MapNxPriority(priority), -2)))
	{
		delete handle;
		return false;
	}

	// Publish the handle before the thread can run: entry() may use *outHandle as its first action
	*outHandle = handle;

	if(R_FAILED(threadStart(&handle->thread)))
	{
		*outHandle = nullptr;
		threadClose(&handle->thread);
		delete handle;
		return false;
	}

	return true;
}

void NxThreadDriver::joinThread(void * thread)
{
	if(!thread)
		return;

	NxThreadHandle * handle = static_cast<NxThreadHandle *>(thread);
	threadWaitForExit(&handle->thread);
	threadClose(&handle->thread);
	delete handle;
}

bool NxThreadDriver::joinThreadTimeout(void * thread, uint32_t timeoutMs)
{
	if(!thread)
		return true;

	NxThreadHandle * handle = static_cast<NxThreadHandle *>(thread);

	// A thread's kernel handle is signalled when it exits, so this really times out
	if(R_FAILED(waitSingleHandle(handle->thread.handle, (uint64_t)timeoutMs * 1000000ULL)))
		return false;

	joinThread(thread);
	return true;
}

void NxThreadDriver::cancelThread(void * thread)
{
	if(!thread)
		return;

	// The kernel has no way to terminate a thread from outside. Same as the LWP backend:
	// park it and leak its stack and handle rather than free memory it may still be using.
	NxThreadHandle * handle = static_cast<NxThreadHandle *>(thread);
	threadPause(&handle->thread);
}

void NxThreadDriver::suspendThread(void * thread)
{
	if(!thread)
		return;

	NxThreadHandle * handle = static_cast<NxThreadHandle *>(thread);
	if(R_SUCCEEDED(threadPause(&handle->thread)))
		handle->suspended = true;
}

void NxThreadDriver::resumeThread(void * thread)
{
	if(!thread)
		return;

	NxThreadHandle * handle = static_cast<NxThreadHandle *>(thread);
	if(R_SUCCEEDED(threadResume(&handle->thread)))
		handle->suspended = false;
}

bool NxThreadDriver::isThreadSuspended(void * thread)
{
	if(!thread)
		return false;

	return static_cast<NxThreadHandle *>(thread)->suspended;
}

void * NxThreadDriver::createMutex()
{
	LibnxMutex * mutex = new (std::nothrow) LibnxMutex();
	if(mutex)
		mutexInit(mutex);
	return mutex;
}

void NxThreadDriver::destroyMutex(void * mutex)
{
	delete static_cast<LibnxMutex *>(mutex);
}

void NxThreadDriver::lockMutex(void * mutex)
{
	if(mutex)
		mutexLock(static_cast<LibnxMutex *>(mutex));
}

void NxThreadDriver::unlockMutex(void * mutex)
{
	if(mutex)
		mutexUnlock(static_cast<LibnxMutex *>(mutex));
}

void * NxThreadDriver::createCond()
{
	CondVar * cond = new (std::nothrow) CondVar();
	if(cond)
		condvarInit(cond);
	return cond;
}

void NxThreadDriver::destroyCond(void * cond)
{
	delete static_cast<CondVar *>(cond);
}

void NxThreadDriver::waitCond(void * cond, void * mutex)
{
	if(!cond || !mutex)
		return;

	// Unlocks the mutex, sleeps, and relocks it before returning, as ThreadDriver::waitCond requires
	condvarWait(static_cast<CondVar *>(cond), static_cast<LibnxMutex *>(mutex));
}

void NxThreadDriver::signalCond(void * cond)
{
	if(!cond)
		return;

	// Wake every waiter: ThreadDriver::signalCond is broadcast-only
	condvarWakeAll(static_cast<CondVar *>(cond));
}

void NxThreadDriver::sleepMilliseconds(uint32_t ms)
{
	svcSleepThread((int64_t)ms * 1000000LL);
}

uintptr_t NxThreadDriver::getCurrentThreadId()
{
	// The thread-local region is unique per thread, and exists for the main thread too
	return reinterpret_cast<uintptr_t>(armGetTls());
}
