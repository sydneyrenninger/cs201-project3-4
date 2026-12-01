// Patient.h
//
// Contributors:
//   Project 4: Sameeksha Sharma (Addition 2: decline rates and deterioration while waiting)
//
// A patient with a condition level from 0 (healthy) to 10 (critical).
//
// Project 4 adds deterioration: while a patient waits, their condition can
// get worse, at their own rate:
//   Fast   - one level worse every tick (15 min) of waiting
//   Slow   - one level worse every kSlowDeclineTicks ticks (1 hour) of waiting
//   Stable - never gets worse while waiting
// Every patient, whatever their rate, also keeps the Project 3 time limit:
// anyone not seen within it goes straight to critical (level 10). For stable
// patients that limit is the only way they can become critical.
#pragma once

#include <string>

#include "Person.h"

class Doctor;

enum class PatientStatus {
    NotArrived,    // listed in the dataset but has not come in yet
    Waiting,       // in the waiting room / triage queue
    InTreatment,   // being seen by a doctor
    Discharged     // treated and has left the hospital
};

enum class DeclineRate { Stable, Slow, Fast };

const char* toString(PatientStatus status);
const char* toString(DeclineRate rate);
// "fast" / "slow" / "stable" (any case) -> rate. Throws std::invalid_argument.
DeclineRate parseDeclineRate(const std::string& text);

class Patient : public Person {
public:
    static constexpr int kHealthy = 0;
    static constexpr int kCritical = 10;
    static constexpr int kSlowDeclineTicks = 4;   // a slow decliner gets worse once an hour

    Patient(std::string name, int age, std::string dob, int condition, std::string ailment, int arrivalTick,
            int criticalLimitTicks, DeclineRate rate = DeclineRate::Slow);

    int condition() const { return condition_; }
    int initialCondition() const { return initialCondition_; }
    int worstCondition() const { return worstCondition_; }   // highest level reached
    bool isCritical() const { return condition_ >= kCritical; }
    bool wentCritical() const { return wentCritical_; }   // reached level 10 while waiting
    const std::string& ailment() const { return ailment_; }
    int arrivalTick() const { return arrivalTick_; }
    int criticalLimitTicks() const { return criticalLimitTicks_; }
    DeclineRate declineRate() const { return rate_; }
    int timesWorsened() const { return timesWorsened_; }
    int handoffs() const { return handoffs_; }   // times a doctor's shift ended mid-treatment
    bool isReturning() const { return returning_; }   // had history from an earlier visit
    // Fraction (0-1) of the treatment already done by doctors whose shift
    // ended part-way through. The next doctor only does the rest.
    double treatmentProgress() const { return treatmentProgress_; }

    PatientStatus status() const { return status_; }
    Doctor* doctor() const { return doctor_; }
    int treatmentStartTick() const { return treatmentStartTick_; }   // most recent start
    int dischargeTick() const { return dischargeTick_; }

    // Total ticks spent waiting (all waiting stretches if a handoff sent the
    // patient back to the queue), counting up to now while still waiting.
    int ticksWaited(int now) const;
    // Ticks left before this waiting patient hits their time limit
    // (0 if already critical or not waiting).
    int ticksUntilCritical(int now) const;
    // True if this waiting patient gets one level worse at tick now.
    bool declinesAt(int now) const;

    // State changes, driven by Hospital.
    void admit(int tick);
    void markReturning() { returning_ = true; }
    bool worsen();          // +1 level (max 10); returns false if already critical
    void becomeCritical();  // time limit passed: straight to level 10
    void startTreatment(Doctor* doctor, int tick);
    // Treatment interrupted by the end of a shift: back to the waiting room,
    // keeping the fraction of the treatment that was already done.
    void returnToQueue(int tick, double fractionDone);
    void discharge(int tick);

private:
    int condition_;
    int initialCondition_;
    int worstCondition_;
    std::string ailment_;
    int arrivalTick_;
    int criticalLimitTicks_;
    DeclineRate rate_;

    PatientStatus status_ = PatientStatus::NotArrived;
    bool wentCritical_ = false;
    bool returning_ = false;
    int timesWorsened_ = 0;
    int handoffs_ = 0;
    double treatmentProgress_ = 0.0;
    Doctor* doctor_ = nullptr;
    int admitTick_ = -1;
    int waitStartTick_ = -1;     // start of the current waiting stretch
    int waitedBefore_ = 0;       // ticks waited in earlier stretches
    int treatmentStartTick_ = -1;
    int dischargeTick_ = -1;
};
