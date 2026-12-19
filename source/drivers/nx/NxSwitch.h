/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxSwitch.h
 *
 * Include this instead of <switch.h> in any file that also uses libgui's
 * driver headers.
 *
 * libnx names three of its types Thread, Mutex and AudioDriver, the same as
 * libgui's own classes, so the two cannot be declared in one translation
 * unit. The libnx ones are renamed on the way in: they are LibnxThread,
 * LibnxMutex and LibnxAudioDriver after this header, and Thread, Mutex and
 * AudioDriver mean libgui's. libnx declares everything as extern "C", so the
 * rename has no effect on linking.
 *
 * Include this before libgui's driver headers.
 ***************************************************************************/
#pragma once

#define Thread LibnxThread
#define Mutex LibnxMutex
#define AudioDriver LibnxAudioDriver
#include <switch.h>
#undef AudioDriver
#undef Mutex
#undef Thread
