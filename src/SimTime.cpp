// SimTime.cpp
//
// Contributors:
//   Shared by the team (simulation clock helpers)
//
#include "SimTime.h"

#include <cstdio>
#include <stdexcept>

namespace simtime {

std::string formatHHMM(int minuteOfDay) {
    char buf[8];
    std::snprintf(buf, sizeof buf, "%02d:%02d", (minuteOfDay / 60) % 24, minuteOfDay % 60);
    return buf;
}

std::string formatClock(int tick) {
    return "Day " + std::to_string(dayOf(tick)) + " " + formatHHMM(minuteOfDay(tick));
}

std::string formatDuration(int ticks) {
    int minutes = ticks * kMinutesPerTick;
    if (minutes < 60) return std::to_string(minutes) + "m";
    std::string s = std::to_string(minutes / 60) + "h";
    if (minutes % 60) s += " " + std::to_string(minutes % 60) + "m";
    return s;
}

int daysFromCivil(int y, int m, int d) {
    // Howard Hinnant's days_from_civil: count from March so leap day is last.
    y -= m <= 2 ? 1 : 0;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const int yoe = y - era * 400;
    const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

int parseDate(const std::string& text) {
    int y = 0, m = 0, d = 0;
    char extra = 0;
    if (text.size() != 10 || std::sscanf(text.c_str(), "%d-%d-%d%c", &y, &m, &d, &extra) != 3 || m < 1 || m > 12 ||
        d < 1 || d > 31)
        throw std::invalid_argument("expected a date like 2026-11-16 but got \"" + text + "\"");
    return daysFromCivil(y, m, d);
}

std::string formatDate(int tick) {
    // civil_from_days, the inverse of daysFromCivil.
    int z = daysFromCivil(kStartYear, kStartMonth, kStartDay) + (dayOf(tick) - 1) + 719468;
    const int era = (z >= 0 ? z : z - 146096) / 146097;
    const int doe = z - era * 146097;
    const int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int mp = (5 * doy + 2) / 153;
    const int d = doy - (153 * mp + 2) / 5 + 1;
    const int m = mp + (mp < 10 ? 3 : -9);
    const int y = yoe + era * 400 + (m <= 2 ? 1 : 0);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d", y, m, d);
    return buf;
}

int parseHHMM(const std::string& text) {
    int h = -1, m = -1;
    char extra = 0;
    if (std::sscanf(text.c_str(), "%d:%d%c", &h, &m, &extra) != 2 || h < 0 || h > 23 || m < 0 || m > 59)
        throw std::invalid_argument("expected a time like 07:30 but got \"" + text + "\"");
    return h * 60 + m;
}

}  // namespace simtime
