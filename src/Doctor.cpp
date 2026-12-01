// Doctor.cpp
//
// Contributors:
//   Project 4: Anh Thu Nguyen (Addition 3: on/off duty and handoffs when a shift ends)
//
#include "Doctor.h"

#include <algorithm>
#include <cmath>

#include "Patient.h"
#include "SimTime.h"

Doctor::Doctor(std::string name, int age, std::string dob, int skill, int shiftStartMinute, int shiftEndMinute)
    : Person(std::move(name), age, std::move(dob)),
      skill_(std::max(kMinSkill, std::min(kMaxSkill, skill))),
      shiftStart_(shiftStartMinute),
      shiftEnd_(shiftEndMinute) {}

std::string Doctor::shiftString() const {
    return simtime::formatHHMM(shiftStart_) + "-" + simtime::formatHHMM(shiftEnd_);
}

bool Doctor::isOnShift(int minuteOfDay) const {
    if (shiftStart_ == shiftEnd_) return true;   // 24-hour shift
    if (shiftStart_ < shiftEnd_) return minuteOfDay >= shiftStart_ && minuteOfDay < shiftEnd_;
    return minuteOfDay >= shiftStart_ || minuteOfDay < shiftEnd_;   // overnight
}

int Doctor::treatmentTicksFor(const Patient& patient) const {
    // One tick of setup plus work that grows with the condition and shrinks
    // with skill. Level 10 with skill 10 -> 3 ticks (45 m); with skill 3 -> 9
    // ticks (2 h 15 m). Level 2 with skill 9 -> 2 ticks (30 m).
    // A handed-off patient keeps the work already done: the new doctor spends
    // one tick catching up on the case, then does only what is left.
    int work = std::max(1, patient.condition()) * (12 - skill_);
    int full = (work + 11) / 12;
    double left = full * (1.0 - patient.treatmentProgress());
    return 1 + static_cast<int>(std::ceil(left - 1e-9));
}

void Doctor::beginTreatment(Patient* patient, int ticks) {
    patient_ = patient;
    ticksRemaining_ = std::max(1, ticks);
    ticksTotal_ = ticksRemaining_;
    startProgress_ = patient ? patient->treatmentProgress() : 0.0;
}

Patient* Doctor::advanceTreatment() {
    if (!patient_) return nullptr;
    if (--ticksRemaining_ > 0) return nullptr;
    Patient* done = patient_;
    patient_ = nullptr;
    ticksRemaining_ = 0;
    ++patientsSeen_;
    return done;
}

Patient* Doctor::stopTreatment() {
    Patient* p = patient_;
    patient_ = nullptr;
    ticksRemaining_ = 0;
    if (p) ++handoffs_;
    return p;
}

double Doctor::fractionDone() const {
    if (!patient_ || ticksTotal_ <= 0) return 0.0;
    // This doctor's share covers the part that was left when they started.
    double mine = static_cast<double>(ticksTotal_ - ticksRemaining_) / ticksTotal_;
    return startProgress_ + (1.0 - startProgress_) * mine;
}
