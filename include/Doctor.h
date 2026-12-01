// Doctor.h
//
// Contributors:
//   Project 4: Anh Thu Nguyen (Addition 3: on/off duty and handoffs when a shift ends)
//
// A doctor with a skill level (1-10) and a daily shift. Higher skill means a
// shorter treatment time. In Project 4 the ShiftScheduler decides when a
// doctor is on duty: only on-duty doctors are in the doctor B-Tree and in the
// pool of available doctors. When a shift ends mid-treatment, the patient is
// handed back to triage (stopTreatment).
#pragma once

#include <string>

#include "Person.h"

class Patient;

class Doctor : public Person {
public:
    static constexpr int kMinSkill = 1;
    static constexpr int kMaxSkill = 10;

    // Shift times are minutes after midnight. A shift whose end is earlier
    // than its start runs overnight (e.g. 22:00-06:00).
    Doctor(std::string name, int age, std::string dob, int skill, int shiftStartMinute, int shiftEndMinute);

    int skill() const { return skill_; }
    int shiftStart() const { return shiftStart_; }
    int shiftEnd() const { return shiftEnd_; }
    std::string shiftString() const;   // "07:00-19:00"
    bool isOnShift(int minuteOfDay) const;   // by the clock alone
    bool worksAllDay() const { return shiftStart_ == shiftEnd_; }

    // Set by the ShiftScheduler when the shift starts / ends.
    bool onDuty() const { return onDuty_; }
    void setOnDuty(bool on) { onDuty_ = on; }

    bool isBusy() const { return patient_ != nullptr; }
    Patient* currentPatient() const { return patient_; }
    int ticksRemaining() const { return ticksRemaining_; }
    int patientsSeen() const { return patientsSeen_; }

    // How many ticks this doctor needs for a patient: sicker patients take
    // longer and more skilled doctors work faster. If an earlier doctor had
    // already done part of the treatment, only the rest is counted.
    int treatmentTicksFor(const Patient& patient) const;

    void beginTreatment(Patient* patient, int ticks);
    // Advances the current treatment by one tick. Returns the patient when
    // the treatment finishes (the doctor is then free), otherwise nullptr.
    Patient* advanceTreatment();
    // Ends the current treatment early (shift over). Returns the patient, who
    // has not been discharged and must go back to triage.
    Patient* stopTreatment();
    // Fraction of the current treatment that is done (0 if not treating).
    // Counts the work an earlier doctor did before a handoff.
    double fractionDone() const;
    int handoffs() const { return handoffs_; }

private:
    int skill_;
    int shiftStart_;
    int shiftEnd_;

    Patient* patient_ = nullptr;
    int ticksRemaining_ = 0;
    int ticksTotal_ = 0;           // length of the current treatment
    double startProgress_ = 0.0;   // patient's progress when this treatment began
    int patientsSeen_ = 0;
    int handoffs_ = 0;
    bool onDuty_ = false;
};
