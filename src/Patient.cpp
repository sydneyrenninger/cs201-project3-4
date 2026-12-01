// Patient.cpp
//
// Contributors:
//   Project 4: Sameeksha Sharma (Addition 2: decline rates and deterioration while waiting)
//
#include "Patient.h"

#include <algorithm>
#include <stdexcept>

#include "PersonKey.h"

const char* toString(PatientStatus status) {
    switch (status) {
        case PatientStatus::NotArrived: return "Not arrived";
        case PatientStatus::Waiting: return "Waiting";
        case PatientStatus::InTreatment: return "In treatment";
        case PatientStatus::Discharged: return "Discharged";
    }
    return "?";
}

const char* toString(DeclineRate rate) {
    switch (rate) {
        case DeclineRate::Stable: return "stable";
        case DeclineRate::Slow: return "slow";
        case DeclineRate::Fast: return "fast";
    }
    return "?";
}

DeclineRate parseDeclineRate(const std::string& text) {
    const std::string t = toLower(trim(text));
    if (t == "fast") return DeclineRate::Fast;
    if (t == "slow") return DeclineRate::Slow;
    if (t == "stable") return DeclineRate::Stable;
    throw std::invalid_argument("decline must be fast, slow or stable, got \"" + text + "\"");
}

Patient::Patient(std::string name, int age, std::string dob, int condition, std::string ailment, int arrivalTick,
                 int criticalLimitTicks, DeclineRate rate)
    : Person(std::move(name), age, std::move(dob)),
      condition_(std::max(kHealthy, std::min(kCritical, condition))),
      initialCondition_(condition_),
      worstCondition_(condition_),
      ailment_(std::move(ailment)),
      arrivalTick_(arrivalTick),
      criticalLimitTicks_(std::max(1, criticalLimitTicks)),
      rate_(rate) {}

int Patient::ticksWaited(int now) const {
    if (admitTick_ < 0) return 0;
    int current = (status_ == PatientStatus::Waiting) ? std::max(0, now - waitStartTick_) : 0;
    return waitedBefore_ + current;
}

int Patient::ticksUntilCritical(int now) const {
    if (isCritical() || status_ != PatientStatus::Waiting) return 0;
    return std::max(0, criticalLimitTicks_ - ticksWaited(now));
}

bool Patient::declinesAt(int now) const {
    if (status_ != PatientStatus::Waiting || isCritical()) return false;
    const int waited = ticksWaited(now);
    if (waited <= 0) return false;   // not on the tick they arrive or come back
    switch (rate_) {
        case DeclineRate::Fast: return true;
        case DeclineRate::Slow: return waited % kSlowDeclineTicks == 0;
        case DeclineRate::Stable: return false;
    }
    return false;
}

void Patient::admit(int tick) {
    status_ = PatientStatus::Waiting;
    admitTick_ = tick;
    waitStartTick_ = tick;
}

bool Patient::worsen() {
    if (isCritical()) return false;
    ++condition_;
    ++timesWorsened_;
    worstCondition_ = std::max(worstCondition_, condition_);
    if (isCritical()) wentCritical_ = true;
    return true;
}

void Patient::becomeCritical() {
    if (!isCritical()) wentCritical_ = true;
    condition_ = kCritical;
    worstCondition_ = kCritical;
}

void Patient::startTreatment(Doctor* doctor, int tick) {
    waitedBefore_ += std::max(0, tick - waitStartTick_);
    status_ = PatientStatus::InTreatment;
    doctor_ = doctor;
    treatmentStartTick_ = tick;
}

void Patient::returnToQueue(int tick, double fractionDone) {
    treatmentProgress_ = std::max(0.0, std::min(1.0, fractionDone));
    status_ = PatientStatus::Waiting;
    doctor_ = nullptr;
    waitStartTick_ = tick;
    ++handoffs_;
}

void Patient::discharge(int tick) {
    status_ = PatientStatus::Discharged;
    condition_ = kHealthy;
    dischargeTick_ = tick;
}
