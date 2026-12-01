// History.h
//
// Contributors:
//   Project 4: Long Huynh (Addition 4: visits, history stacks and follow-ups)
//
// Patient history records (Project 4, Addition 4).
//
//   Visit       one visit: date, diagnosis (ailment), treatment, doctor
//   VisitStack  all visits of one patient; the top is the most recent visit
//   HistoryTable  hash table PersonKey -> VisitStack for every patient ever seen
//
// The key is name + age + date of birth (PersonKey). The assignment says the
// date of birth is unique for a given name and age, so the key is unique.
#pragma once

#include <string>

#include "HashTable.h"
#include "PersonKey.h"
#include "Stack.h"

struct Visit {
    std::string date;          // "2026-11-16"
    std::string time;          // "08:45" (empty for some imported records)
    std::string diagnosis;     // the ailment the patient came in with
    std::string treatment;     // what was done
    std::string doctor;        // treating doctor's name (without "Dr.")
    int arrivalLevel = -1;     // condition on arrival, -1 if not recorded
    int worstLevel = -1;       // highest condition reached while waiting, -1 if not recorded
    std::string followUpOf;    // date of the visit this one follows up, or empty
};

// A visit read from data/history.csv (from before the simulation started).
struct HistoryRecord {
    PersonKey key;
    Visit visit;
};

using VisitStack = Stack<Visit>;
using HistoryTable = HashTable<PersonKey, VisitStack, PersonKeyHash>;

// A visit within this many days of the previous one is recorded as a follow-up.
constexpr int kFollowUpWindowDays = 30;

// The treatment written into a visit record, picked from the diagnosis
// (keywords such as "fracture", "chest pain", "asthma") and how serious the
// patient was at their worst.
std::string treatmentFor(const std::string& diagnosis, int worstLevel);

// One line describing a visit, e.g.
// "2026-11-16 08:45  Broken wrist - X-ray, splint and cast (Dr. Maya Patel)".
std::string describeVisit(const Visit& v);
