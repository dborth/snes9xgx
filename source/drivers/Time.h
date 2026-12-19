/****************************************************************************
 * libgui
 * Daryl Borth 2009-2026
 * Time.h
 *
 * Platform-agnostic monotonic timing.
 ***************************************************************************/
#pragma once

#include <cstdint>

#if defined(__WIIU__)
#include <coreinit/time.h>
#elif defined(__SWITCH__)
// The counter is read directly rather than through libnx's counter.h to avoid pulling in u8..u64 typedefs
#define NX_TICKS_TO_NS(t) (((t) * 625ULL) / 12ULL) // the counter runs at 19.2 MHz
#else
#include <ogc/timesupp.h>
#endif

//!An opaque monotonic timestamp, returned by SystemTime::now(). Not
//!wall-clock time, has no defined epoch.
typedef uint64_t Ticks;

class SystemTime
{
	public:
		//!\return the current monotonic timestamp
		static inline Ticks now()
		{
			#if defined(__WIIU__)
			return (Ticks)OSGetSystemTime();
			#elif defined(__SWITCH__)
			return (Ticks)({ uint64_t nxTick; __asm__ volatile("mrs %0, cntpct_el0" : "=r"(nxTick)); nxTick; });
			#else
			return (Ticks)SYS_GetSystemTime();
			#endif
		}

		//!\return whole seconds elapsed between two now() samples
		//!\param start the earlier sample
		//!\param end the later sample - must not be earlier than start
		static inline uint32_t diffSecs(Ticks start, Ticks end)
		{
			#if defined(__WIIU__)
			return (uint32_t)OSTicksToSeconds((int64_t)(end - start));
			#elif defined(__SWITCH__)
			return (uint32_t)(NX_TICKS_TO_NS(end - start) / 1000000000ULL);
			#else
			return diff_sec(start, end);
			#endif
		}

		//!\return whole milliseconds elapsed between two now() samples
		//!\param start the earlier sample
		//!\param end the later sample - must not be earlier than start
		static inline uint32_t diffMillisecs(Ticks start, Ticks end)
		{
			#if defined(__WIIU__)
			return (uint32_t)OSTicksToMilliseconds((int64_t)(end - start));
			#elif defined(__SWITCH__)
			return (uint32_t)(NX_TICKS_TO_NS(end - start) / 1000000ULL);
			#else
			return diff_msec(start, end);
			#endif
		}

		//!\return whole microseconds elapsed between two now() samples.
		//!This is the granularity an emulator core's frame-sync loop
		//!actually needs.
		//!\param start the earlier sample
		//!\param end the later sample - must not be earlier than start
		static inline uint32_t diffMicrosecs(Ticks start, Ticks end)
		{
			#if defined(__WIIU__)
			return (uint32_t)OSTicksToMicroseconds((int64_t)(end - start));
			#elif defined(__SWITCH__)
			return (uint32_t)(NX_TICKS_TO_NS(end - start) / 1000ULL);
			#else
			return diff_usec(start, end);
			#endif
		}
};
