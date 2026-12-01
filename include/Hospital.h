// Hospital.h
//
// Contributors:
//   Shared engine; each member added the parts for their own addition:
//     Sydney Renninger - deleting patients and doctors from the B-Trees (Addition 1)
//     Sameeksha Sharma - triage priority queue and deterioration (Addition 2)
//     Anh Thu Nguyen - shift changes, available-doctor pool and handoffs (Addition 3)
//     Long Huynh - recording visits, history lookup and follow-ups (Addition 4)
//
// The simulation engine. It owns every patient and doctor, keeps the people
// who are in the hospital right now in B-Trees, keeps waiting patients in a
// priority queue, schedules shifts, and keeps every patient's visit history
// in a hash table of stacks. The clock moves one tick at a time.
//
// One tick (step) does, in order:
//   1. advance every treatment. A finished patient is discharged: deleted
//      from the patient B-Tree, and the visit is pushed onto their history
//      stack in the hash table.
//   2. shift changes from the ShiftScheduler. A doctor whose shift ends is
//      deleted from the doctor B-Tree; if they were treating someone, that
//      patient goes back into triage. A doctor whose shift starts is inserted
//      into the doctor B-Tree and the pool of available doctors.
//   3. admit patients whose arrival time has come: insert into the patient
//      B-Tree and the triage queue. A hash lookup finds returning patients.
//   4. deterioration: waiting patients get worse at their own rate (fast,
//      slow, stable); anyone past their time limit becomes critical.
//   5. matching: the highest-skill available doctor takes the most urgent
//      waiting patient, and so on, and opens their chart (peek at the top of
//      the history stack).
#pragma once

#include <deque>
#include <memory>
#include <queue>
#include <string>
#include <vector>

#include "BTree.h"
#include "Doctor.h"
#include "History.h"
#include "Patient.h"
#include "PersonKey.h"
#include "ShiftScheduler.h"
#include "SimTime.h"

// One entry in the triage priority queue. The condition is copied in when the
// entry is pushed. A heap cannot update a priority in place, so whenever a
// patient's condition changes we push a new entry and leave the old one; the
// old one is "stale" (its level no longer matches) and is skipped when popped.
struct TriageEntry {
    int condition;
    int arrivalTick;
    long long order;   // insertion counter, final tie-breaker
    Patient* patient;
};

// std::priority_queue puts the "largest" element on top. An entry is
// "smaller" (lower priority) if its condition is lower, or if it is equal and
// the patient arrived later (has waited less).
struct TriageOrder {
    bool operator()(const TriageEntry& a, const TriageEntry& b) const {
        if (a.condition != b.condition) return a.condition < b.condition;
        if (a.arrivalTick != b.arrivalTick) return a.arrivalTick > b.arrivalTick;
        return a.order > b.order;
    }
};

// Pool of available doctors: higher skill = higher priority; ties by key.
struct AvailableDoctorOrder {
    bool operator()(const Doctor* a, const Doctor* b) const {
        if (a->skill() != b->skill()) return a->skill() < b->skill();
        return b->key() < a->key();
    }
};

struct HospitalStats {
    int notYetArrived = 0;     // includes check-ins held back (see Hospital::admitArrivals)
    int waiting = 0;
    int inTreatment = 0;
    int discharged = 0;
    int wentCritical = 0;
    int doctorsOnDuty = 0;
    double averageWaitTicks = 0.0;   // over patients whose treatment has started
    // Project 4
    int deteriorations = 0;          // +1 level events while waiting
    int handoffs = 0;                // treatments interrupted by a shift ending
    int returningPatients = 0;       // arrivals that already had history
    int followUps = 0;               // visits recorded as a follow-up
    std::size_t historyPatients = 0; // keys in the history hash table
    std::size_t historyVisits = 0;   // visits across all stacks
};

// A patient's full history, found in the hash table.
struct HistoryMatch {
    PersonKey key;
    const VisitStack* visits;   // valid until the next tick (see HashTable.h)
};

// Result of a lookup from the GUI or console.
struct LookupResult {
    bool ok = false;
    bool exact = false;           // true: "name, age, dob" search; false: name prefix search
    std::string query;            // what was searched for
    std::string message;
    std::vector<const Patient*> patients;     // in the hospital now (patient B-Tree)
    std::vector<const Doctor*> doctors;       // on duty now (doctor B-Tree)
    std::vector<HistoryMatch> histories;      // visit history (hash table)
    int patientNodesVisited = 0;  // exact searches only
    int doctorNodesVisited = 0;
    int historyKeysCompared = 0;  // exact searches only: keys compared in the hash bucket
};

class Hospital {
public:
    // t = 3: every node holds 2-5 keys. See README.md for why.
    static constexpr int kBTreeDegree = 3;
    using PatientTree = BTree<PersonKey, Patient*, kBTreeDegree>;
    using DoctorTree = BTree<PersonKey, Doctor*, kBTreeDegree>;
    // Sorted index of every key in the history table (the value is unused).
    // A hash table has no order, so name-prefix lookups range-search this
    // index and then do one hash lookup per match.
    using HistoryIndex = BTree<PersonKey, bool, kBTreeDegree>;

    static constexpr int kDefaultStartTick = 6 * simtime::kTicksPerHour;   // Day 1, 06:00
    static constexpr std::size_t kMaxLogLines = 500;

    // The same person may appear in patients more than once (a returning
    // patient); each row is one visit. history holds visits from before the
    // simulation started. Throws std::runtime_error if two doctors share a
    // key or one person is listed twice with the same arrival time.
    Hospital(std::vector<std::unique_ptr<Doctor>> doctors, std::vector<std::unique_ptr<Patient>> patients,
             int startTick = kDefaultStartTick, std::vector<HistoryRecord> history = {});

    // Loads data/doctors.csv-, patients.csv- and (optionally) history.csv-style files.
    static std::unique_ptr<Hospital> fromFiles(const std::string& doctorsCsv, const std::string& patientsCsv,
                                               const std::string& historyCsv = "");

    void step();                 // advance the clock by one tick
    void advance(int ticks);     // step() repeated

    int tick() const { return tick_; }
    std::string clock() const { return simtime::formatClock(tick_); }
    bool finished() const;       // everyone has arrived and been discharged

    // Waiting patients, highest priority first (the order they will be seen).
    std::vector<const Patient*> waitingInPriorityOrder() const;
    // Free, on-duty doctors, highest skill first (the order they take patients).
    std::vector<const Doctor*> availableDoctorsInPriorityOrder() const;
    const std::vector<std::unique_ptr<Doctor>>& doctors() const { return doctors_; }
    const std::vector<std::unique_ptr<Patient>>& patients() const { return patients_; }
    const std::deque<std::string>& log() const { return log_; }   // oldest first
    HospitalStats stats() const;

    // Query forms: "Sam"                     -> everyone whose name starts with "Sam"
    //              "Sam Lee, 34, 1992-02-14" -> exact B-Tree searches + hash lookup
    // A leading "Dr." is ignored. Searches the patient and doctor B-Trees
    // (people in the hospital now) and the history hash table.
    LookupResult lookup(const std::string& query) const;

    // A doctor's follow-up note: pushes a new visit on top of the patient's
    // history stack (copying the last diagnosis, with the new treatment).
    // Older visits are never edited. key is "name, age, YYYY-MM-DD".
    // Returns false and sets *message if the key is bad or has no history.
    bool addFollowUp(const std::string& key, const std::string& note, std::string* message = nullptr);

    const PatientTree& patientTree() const { return patientTree_; }
    const DoctorTree& doctorTree() const { return doctorTree_; }
    const HistoryTable& history() const { return history_; }
    const HistoryIndex& historyIndex() const { return historyIndex_; }
    const ShiftScheduler& scheduler() const { return scheduler_; }

    // "name, age, YYYY-MM-DD" -> key. Returns false and sets *error if malformed.
    static bool parseKey(const std::string& text, PersonKey* key, std::string* error = nullptr);

private:
    void finishTreatments();
    void changeShifts();
    void admitArrivals();
    void updateWaitingPatients();
    void assignDoctors();

    void admit(Patient* p);
    void goOnDuty(Doctor* d);
    void goOffDuty(Doctor* d);
    void recordVisit(const Patient& p, const Doctor& d);

    void pushTriage(Patient* patient);
    Patient* popNextPatient();
    static bool isCurrent(const TriageEntry& entry);
    static bool isAvailable(const Doctor* d) { return d->onDuty() && !d->isBusy(); }
    Doctor* topAvailableDoctor();
    void logEvent(const std::string& text);

    std::vector<std::unique_ptr<Doctor>> doctors_;
    std::vector<std::unique_ptr<Patient>> patients_;   // one per visit, sorted by arrival time
    std::size_t nextArrival_ = 0;                      // first patient not yet admitted
    std::vector<Patient*> heldBack_;                   // still here from an earlier visit (rare)

    // Only people in the hospital right now. Patients are inserted on arrival
    // and deleted on discharge; doctors are inserted when their shift starts
    // and deleted when it ends.
    PatientTree patientTree_;
    DoctorTree doctorTree_;

    std::priority_queue<TriageEntry, std::vector<TriageEntry>, TriageOrder> triage_;
    long long triageCounter_ = 0;

    // Doctors who can take a patient, best first. Like triage, it uses lazy
    // deletion: entries for doctors who went off duty or got busy are skipped.
    std::priority_queue<Doctor*, std::vector<Doctor*>, AvailableDoctorOrder> available_;
    ShiftScheduler scheduler_;

    HistoryTable history_;          // PersonKey -> stack of visits
    HistoryIndex historyIndex_;     // the same keys, sorted (for prefix search)
    std::size_t visitCount_ = 0;

    int deteriorations_ = 0;
    int handoffs_ = 0;
    int returningPatients_ = 0;
    int followUps_ = 0;

    std::deque<std::string> log_;
    int tick_;
};
