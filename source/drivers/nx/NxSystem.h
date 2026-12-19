/****************************************************************************
 * FCE Ultra GX
 *
 * Daryl Borth 2026
 *
 * NxSystem.h
 *
 * Switch system queries for app code. A separate function rather than part of Platform because
 * it is only the Switch's, and so that app code need not include libnx: its u8..u64 typedefs
 * clash with the emulator core's.
 ***************************************************************************/
#pragma once

//! The console's system language, as libnx's SetLanguage numbers it (SetLanguage_JA is 0,
//! SetLanguage_ENUS 1, FR 2, DE 3, IT 4, ES 5, ZHCN 6, KO 7, NL 8, PT 9, RU 10, ZHTW 11, ENGB 12,
//! FRCA 13, ES419 14, ZHHANS 15, ZHHANT 16, PTBR 17), or -1 if it could not be read.
int NxGetSystemLanguage();
