// ShiftScheduler.h
//
// Contributors:
//   Project 4: Anh Thu Nguyen (Addition 3: shift-start queue and shift-end heap)
//
// Decides which doctors are working at each tick (Project 4, Addition 3).
//
//   starts_  a FIFO queue of upcoming shift starts, in time order. Shifts
//            repeat every day, so when a doctor's shift starts we pop them
//            off the front and push their start for the next day onto the
//            back. Every start in the queue is within the next 24 hours and
//            tomorrow's start is later than all of them, so the queue stays
//            in time order without ever being sorted again.
//   ends_    a min-heap (priority queue) of the shifts that are running now,
//            ordered by end time, so the next shift to end is always on top.
//
// Hospital calls shiftsEndingBy(tick) and then shiftsStartingBy(tick) once per
// tick and puts doctors on or off duty from the results. Doctors with a
// 24-hour shift (start == end) are on duty the whole time and never appear
// in either structure.
#pragma once

#include <memory>
#include <queue>
#include <vector>

#include "Doctor.h"

struct ShiftEvent {
    int tick;        // when the shift starts (in starts_) or ends (in ends_)
    Doctor* doctor;
};

class ShiftScheduler {
public:
    // Fills the start queue. Returns the doctors who are on duty at startTick
    // (their shift is already running, or they work 24 hours); their shift end
    // is scheduled, and they should be put on duty right away.
    std::vector<Doctor*> begin(const std::vector<std::unique_ptr<Doctor>>& doctors, int startTick);

    // Pops every shift that ends at or before tick, soonest first.
    std::vector<Doctor*> shiftsEndingBy(int tick);
    // Pops every shift that starts at or before tick, in queue order. Each one
    // gets its end scheduled and its next-day start pushed onto the queue.
    std::vector<Doctor*> shiftsStartingBy(int tick);

    // Copies for the GUI / console / tests (the real structures are untouched).
    std::vector<ShiftEvent> upcomingStarts() const;   // queue order
    std::vector<ShiftEvent> upcomingEnds() const;     // soonest first
    // Tick of this doctor's next shift start, or -1 (24-hour doctor).
    int nextStartFor(const Doctor* doctor) const;
    // Tick the doctor's current shift ends, or -1 if not running / 24-hour.
    int currentEndFor(const Doctor* doctor) const;

    // Shift length in ticks (at least 1). 0 for a 24-hour doctor.
    static int shiftLengthTicks(const Doctor& doctor);

private:
    // ends_ is a min-heap: the event that ends later has lower priority.
    struct EndsLater {
        bool operator()(const ShiftEvent& a, const ShiftEvent& b) const {
            if (a.tick != b.tick) return a.tick > b.tick;
            return b.doctor->key() < a.doctor->key();
        }
    };

    std::queue<ShiftEvent> starts_;
    std::priority_queue<ShiftEvent, std::vector<ShiftEvent>, EndsLater> ends_;
};
