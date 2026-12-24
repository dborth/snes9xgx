/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlThreadDriver.cpp
 *
 * Wraps POSIX threads, mutexes and condition variables
 ***************************************************************************/
#include <pthread.h>
#include <signal.h>
#include <time.h>
#include <errno.h>
#include <limits.h>
#include <new>
#include "SdlThreadDriver.h"

namespace
{
	const uint32_t kMinStackSize = 256 * 1024;
	const int kSuspendSignal = SIGUSR2;

	struct SdlThreadHandle
	{
		pthread_t thread;
		ThreadEntry entry = nullptr;
		void * arg = nullptr;
		volatile sig_atomic_t suspended = 0;
	};

	// The handle of the thread running this code, for the suspend signal handler
	thread_local SdlThreadHandle * currentHandle = nullptr;

	void * SdlThreadTrampoline(void * param)
	{
		SdlThreadHandle * handle = static_cast<SdlThreadHandle *>(param);
		currentHandle = handle;
		handle->entry(handle->arg);
		return nullptr;
	}

	// Runs on the target thread when suspendThread() or resumeThread() signals it. A suspended
	// thread waits here with the signal unblocked, so the resume signal wakes it; the flag is
	// checked again after every wake-up, so a stale signal changes nothing.
	void SuspendHandler(int)
	{
		SdlThreadHandle * handle = currentHandle;
		if(!handle)
			return;
		sigset_t waitMask;
		sigfillset(&waitMask);
		sigdelset(&waitMask, kSuspendSignal);
		while(handle->suspended)
			sigsuspend(&waitMask);
	}
}

void SdlThreadDriver::init()
{
	struct sigaction action = {};
	action.sa_handler = SuspendHandler;
	sigemptyset(&action.sa_mask);
	action.sa_flags = 0;
	handlerInstalled = (sigaction(kSuspendSignal, &action, nullptr) == 0);
}

void SdlThreadDriver::shutdown()
{
	if(handlerInstalled)
	{
		signal(kSuspendSignal, SIG_DFL);
		handlerInstalled = false;
	}
}

bool SdlThreadDriver::createThread(ThreadEntry entry, void * arg, uint32_t stackSize, ThreadPriority, void ** outHandle)
{
	SdlThreadHandle * handle = new (std::nothrow) SdlThreadHandle();
	if(!handle)
		return false;
	handle->entry = entry;
	handle->arg = arg;

	pthread_attr_t attr;
	pthread_attr_init(&attr);
	if(stackSize < kMinStackSize)
		stackSize = kMinStackSize;
	pthread_attr_setstacksize(&attr, stackSize);

	// Publish the handle before the thread can run: entry() may use *outHandle as its first action.
	// pthread_create() fills handle->thread before the new thread is started, so a thread that
	// looks at its own handle sees a valid pthread_t.
	*outHandle = handle;
	const int result = pthread_create(&handle->thread, &attr, SdlThreadTrampoline, handle);
	pthread_attr_destroy(&attr);
	if(result != 0)
	{
		*outHandle = nullptr;
		delete handle;
		return false;
	}
	return true;
}

void SdlThreadDriver::joinThread(void * thread)
{
	if(!thread)
		return;
	SdlThreadHandle * handle = static_cast<SdlThreadHandle *>(thread);
	pthread_join(handle->thread, nullptr);
	delete handle;
}

bool SdlThreadDriver::joinThreadTimeout(void * thread, uint32_t timeoutMs)
{
	if(!thread)
		return true;
	SdlThreadHandle * handle = static_cast<SdlThreadHandle *>(thread);

	struct timespec deadline;
	clock_gettime(CLOCK_REALTIME, &deadline);
	deadline.tv_sec += timeoutMs / 1000;
	deadline.tv_nsec += (long)(timeoutMs % 1000) * 1000000L;
	if(deadline.tv_nsec >= 1000000000L)
	{
		deadline.tv_sec++;
		deadline.tv_nsec -= 1000000000L;
	}

	if(pthread_timedjoin_np(handle->thread, nullptr, &deadline) != 0)
		return false; // still running: the handle stays valid
	delete handle;
	return true;
}

void SdlThreadDriver::cancelThread(void * thread)
{
	if(!thread)
		return;
	// Best effort, as the interface says. The thread is asked to stop and left to clean up after
	// itself. Its handle is leaked rather than freed under it: it may still be reading it
	SdlThreadHandle * handle = static_cast<SdlThreadHandle *>(thread);
	pthread_cancel(handle->thread);
	pthread_detach(handle->thread);
}

void SdlThreadDriver::suspendThread(void * thread)
{
	if(!thread)
		return;
	SdlThreadHandle * handle = static_cast<SdlThreadHandle *>(thread);
	handle->suspended = 1;
	pthread_kill(handle->thread, kSuspendSignal);
}

void SdlThreadDriver::resumeThread(void * thread)
{
	if(!thread)
		return;
	SdlThreadHandle * handle = static_cast<SdlThreadHandle *>(thread);
	handle->suspended = 0;
	pthread_kill(handle->thread, kSuspendSignal);
}

bool SdlThreadDriver::isThreadSuspended(void * thread)
{
	return thread && static_cast<SdlThreadHandle *>(thread)->suspended;
}

void * SdlThreadDriver::createMutex()
{
	pthread_mutex_t * mutex = new (std::nothrow) pthread_mutex_t;
	if(mutex)
		pthread_mutex_init(mutex, nullptr);
	return mutex;
}

void SdlThreadDriver::destroyMutex(void * mutex)
{
	if(!mutex)
		return;
	pthread_mutex_destroy(static_cast<pthread_mutex_t *>(mutex));
	delete static_cast<pthread_mutex_t *>(mutex);
}

void SdlThreadDriver::lockMutex(void * mutex)
{
	if(mutex)
		pthread_mutex_lock(static_cast<pthread_mutex_t *>(mutex));
}

void SdlThreadDriver::unlockMutex(void * mutex)
{
	if(mutex)
		pthread_mutex_unlock(static_cast<pthread_mutex_t *>(mutex));
}

void * SdlThreadDriver::createCond()
{
	pthread_cond_t * cond = new (std::nothrow) pthread_cond_t;
	if(cond)
		pthread_cond_init(cond, nullptr);
	return cond;
}

void SdlThreadDriver::destroyCond(void * cond)
{
	if(!cond)
		return;
	pthread_cond_destroy(static_cast<pthread_cond_t *>(cond));
	delete static_cast<pthread_cond_t *>(cond);
}

void SdlThreadDriver::waitCond(void * cond, void * mutex)
{
	if(!cond || !mutex)
		return;
	// Unlocks the mutex, sleeps, and relocks it before returning, as ThreadDriver::waitCond requires
	pthread_cond_wait(static_cast<pthread_cond_t *>(cond), static_cast<pthread_mutex_t *>(mutex));
}

void SdlThreadDriver::signalCond(void * cond)
{
	if(cond)
		pthread_cond_broadcast(static_cast<pthread_cond_t *>(cond)); // broadcast-only, as the interface says
}

void SdlThreadDriver::sleepMilliseconds(uint32_t ms)
{
	struct timespec ts;
	ts.tv_sec = ms / 1000;
	ts.tv_nsec = (long)(ms % 1000) * 1000000L;
	while(nanosleep(&ts, &ts) == -1 && errno == EINTR)
	{
	}
}

uintptr_t SdlThreadDriver::getCurrentThreadId()
{
	return (uintptr_t)pthread_self();
}
