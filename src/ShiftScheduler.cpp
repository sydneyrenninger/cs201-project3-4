// ShiftScheduler.cpp
//
// Contributors:
//   Project 4: Anh Thu Nguyen (Addition 3: shift-start queue and shift-end heap)
//
#include "ShiftScheduler.h"

#include <algorithm>

#include "SimTime.h"

int ShiftScheduler::shiftLengthTicks(const Doctor& d) {
    if (d.worksAllDay()) return 0;
    const int startT = d.shiftStart() / simtime::kMinutesPerTick;
    const int endT = d.shiftEnd() / simtime::kMinutesPerTick;
    const int len = (endT - startT + simtime::kTicksPerDay) % simtime::kTicksPerDay;
    return std::max(1, len);
}

std::vector<Doctor*> ShiftScheduler::begin(const std::vector<std::unique_ptr<Doctor>>& doctors, int startTick) {
    starts_ = {};
    ends_ = {};
    std::vector<Doctor*> onNow;
    std::vector<ShiftEvent> next;

    for (const auto& owned : doctors) {
        Doctor* d = owned.get();
        if (d->worksAllDay()) {
            onNow.push_back(d);
            continue;
        }
        const int len = shiftLengthTicks(*d);
        // The most recent start at or before startTick (today's or yesterday's).
        int st = simtime::toTick(simtime::dayOf(startTick), d->shiftStart());
        if (st > startTick) st -= simtime::kTicksPerDay;
        if (startTick < st + len) {   // that shift is still running
            onNow.push_back(d);
            ends_.push({st + len, d});
        }
        next.push_back({st + simtime::kTicksPerDay, d});
    }

    // The only sort: put the first round of starts in time order (ties by key).
    std::sort(next.begin(), next.end(), [](const ShiftEvent& a, const ShiftEvent& b) {
        if (a.tick != b.tick) return a.tick < b.tick;
        return a.doctor->key() < b.doctor->key();
    });
    for (const ShiftEvent& e : next) starts_.push(e);
    return onNow;
}

std::vector<Doctor*> ShiftScheduler::shiftsEndingBy(int tick) {
    std::vector<Doctor*> out;
    while (!ends_.empty() && ends_.top().tick <= tick) {
        out.push_back(ends_.top().doctor);
        ends_.pop();
    }
    return out;
}

std::vector<Doctor*> ShiftScheduler::shiftsStartingBy(int tick) {
    std::vector<Doctor*> out;
    while (!starts_.empty() && starts_.front().tick <= tick) {
        ShiftEvent e = starts_.front();
        starts_.pop();
        out.push_back(e.doctor);
        ends_.push({e.tick + shiftLengthTicks(*e.doctor), e.doctor});
        starts_.push({e.tick + simtime::kTicksPerDay, e.doctor});   // same time tomorrow, back of the line
    }
    return out;
}

std::vector<ShiftEvent> ShiftScheduler::upcomingStarts() const {
    std::vector<ShiftEvent> out;
    auto copy = starts_;
    while (!copy.empty()) {
        out.push_back(copy.front());
        copy.pop();
    }
    return out;
}

std::vector<ShiftEvent> ShiftScheduler::upcomingEnds() const {
    std::vector<ShiftEvent> out;
    auto copy = ends_;
    while (!copy.empty()) {
        out.push_back(copy.top());
        copy.pop();
    }
    return out;
}

int ShiftScheduler::nextStartFor(const Doctor* doctor) const {
    for (const ShiftEvent& e : upcomingStarts())
        if (e.doctor == doctor) return e.tick;
    return -1;
}

int ShiftScheduler::currentEndFor(const Doctor* doctor) const {
    for (const ShiftEvent& e : upcomingEnds())
        if (e.doctor == doctor) return e.tick;
    return -1;
}
