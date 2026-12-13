/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/const_string.h"

#define TDESKTOP_REQUESTED_ALPHA_VERSION (0ULL)

#ifdef TDESKTOP_ALLOW_CLOSED_ALPHA
#define TDESKTOP_ALPHA_VERSION TDESKTOP_REQUESTED_ALPHA_VERSION
#else // TDESKTOP_ALLOW_CLOSED_ALPHA
#define TDESKTOP_ALPHA_VERSION (0ULL)
#endif // TDESKTOP_ALLOW_CLOSED_ALPHA

// used in Updater.cpp and Setup.iss for Windows
// GiftGram: own identity, so it never mixes with official Telegram.
constexpr auto AppId = "{5731EDD5-0DFA-4562-9FAF-868174377D62}"_cs;
constexpr auto AppNameOld = "GiftGram (Legacy)"_cs;
constexpr auto AppName = "GiftGram"_cs;
constexpr auto AppFile = "GiftGram"_cs;
constexpr auto AppVersion = 7005002;
constexpr auto AppVersionStr = "7.5.2";
constexpr auto AppBetaVersion = false;
constexpr auto AppAlphaVersion = TDESKTOP_ALPHA_VERSION;
