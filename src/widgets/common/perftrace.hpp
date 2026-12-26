// SPDX-FileCopyrightText: 2026 OpenAI
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtGlobal>
#include <chrono>

namespace PerfTrace
{
inline bool enabled()
{
    static const bool trace = qEnvironmentVariableIntValue("DRAWY_LAG_TRACE") > 0;
    return trace;
}

inline qint64 thresholdNs()
{
    static const qint64 threshold = [] {
        bool valid = false;
        const int milliseconds = qEnvironmentVariableIntValue("DRAWY_LAG_THRESHOLD_MS", &valid);
        return qint64(valid && milliseconds > 0 ? milliseconds : 8) * 1'000'000;
    }();
    return threshold;
}

inline qint64 nowNs()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

inline double milliseconds(qint64 nanoseconds)
{
    return static_cast<double>(nanoseconds) / 1'000'000.0;
}
}
