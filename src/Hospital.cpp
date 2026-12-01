// Hospital.cpp
//
// Contributors:
//   Shared engine; each member added the parts for their own addition:
//     Sydney Renninger - deleting patients and doctors from the B-Trees (Addition 1)
//     Sameeksha Sharma - triage priority queue and deterioration (Addition 2)
//     Anh Thu Nguyen - shift changes, available-doctor pool and handoffs (Addition 3)
//     Long Huynh - recording visits, history lookup and follow-ups (Addition 4)
//
#include "Hospital.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <unordered_set>

#include "DataLoader.h"

namespace {

std::string describe(const Patient& p) {
    return p.name() + " (" + std::to_string(p.age()) + ", level " + std::to_string(p.condition()) + ", " +
           p.ailment() + ")";
}

std::string doctorName(const Doctor& d) { return "Dr. " + d.name(); }

std::string plural(std::size_t n, const std::string& word) {
    return std::to_string(n) + " " + word + (n == 1 ? "" : "s");
}

}  // namespace

Hospital::Hospital(std::vector<std::unique_ptr<Doctor>> doctors, std::vector<std::unique_ptr<Patient>> patients,
                   int startTick, std::vector<HistoryRecord> history)
    : doctors_(std::move(doctors)), patients_(std::move(patients)), tick_(startTick) {
    // Doctor keys must be unique (doctors go into the B-Tree as shifts start).
    std::set<PersonKey> doctorKeys;
    for (const auto& d : doctors_)
        if (!doctorKeys.insert(d->key()).second) throw std::runtime_error("duplicate doctor: " + d->key().toString());

    // A person may visit more than once (a returning patient), but not twice
    // at the same moment.
    std::set<std::pair<PersonKey, int>> visits;
    for (const auto& p : patients_)
        if (!visits.insert({p->key(), p->arrivalTick()}).second)
            throw std::runtime_error("patient listed twice at the same time: " + p->key().toString());
    std::stable_sort(patients_.begin(), patients_.end(),
                     [](const std::unique_ptr<Patient>& a, const std::unique_ptr<Patient>& b) {
                         return a->arrivalTick() < b->arrivalTick();
                     });

    // Earlier visits go onto each patient's stack oldest first, so the newest
    // ends up on top.
    std::stable_sort(history.begin(), history.end(), [](const HistoryRecord& a, const HistoryRecord& b) {
        return std::tie(a.visit.date, a.visit.time) < std::tie(b.visit.date, b.visit.time);
    });
    for (HistoryRecord& r : history) {
        history_.getOrInsert(r.key).push(std::move(r.visit));
        historyIndex_.insert(r.key, true);
        ++visitCount_;
    }

    logEvent("Simulation started. " + plural(doctors_.size(), "doctor") + " on staff, " +
             plural(patients_.size(), "patient visit") + " expected, " + plural(history_.size(), "patient") +
             " with earlier history.");
    for (Doctor* d : scheduler_.begin(doctors_, tick_)) goOnDuty(d);
    admitArrivals();
    updateWaitingPatients();
    assignDoctors();
}

std::unique_ptr<Hospital> Hospital::fromFiles(const std::string& doctorsCsv, const std::string& patientsCsv,
                                              const std::string& historyCsv) {
    std::vector<HistoryRecord> history;
    if (!historyCsv.empty()) history = dataloader::loadHistory(historyCsv);
    return std::unique_ptr<Hospital>(new Hospital(dataloader::loadDoctors(doctorsCsv),
                                                  dataloader::loadPatients(patientsCsv), kDefaultStartTick,
                                                  std::move(history)));
}

// ---------------------------------------------------------------------------
// Time steps
// ---------------------------------------------------------------------------

void Hospital::step() {
    ++tick_;
    finishTreatments();
    changeShifts();
    admitArrivals();
    updateWaitingPatients();
    assignDoctors();
}

void Hospital::advance(int ticks) {
    for (int i = 0; i < ticks; ++i) step();
}

bool Hospital::finished() const {
    if (nextArrival_ < patients_.size() || !heldBack_.empty()) return false;
    for (const auto& p : patients_)
        if (p->status() != PatientStatus::Discharged) return false;
    return true;
}

// Step 1: treatments progress; finished patients leave the active B-Tree and
// their visit goes onto their history stack.
void Hospital::finishTreatments() {
    for (const auto& owned : doctors_) {
        Doctor* d = owned.get();
        Patient* done = d->advanceTreatment();
        if (!done) continue;
        done->discharge(tick_);
        patientTree_.remove(done->key());
        recordVisit(*done, *d);
        const VisitStack* stack = history_.find(done->key());
        logEvent(doctorName(*d) + " discharged " + done->name() + " after " +
                 simtime::formatDuration(tick_ - done->treatmentStartTick()) +
                 " of care. Deleted from the patient B-Tree; visit pushed onto their history (" +
                 plural(stack ? stack->size() : 0, "visit") + ").");
        if (d->onDuty()) available_.push(d);
    }
}

void Hospital::recordVisit(const Patient& p, const Doctor& d) {
    Visit v;
    v.date = simtime::formatDate(tick_);
    v.time = simtime::formatHHMM(simtime::minuteOfDay(tick_));
    v.diagnosis = p.ailment();
    v.doctor = d.name();
    v.arrivalLevel = p.initialCondition();
    v.worstLevel = p.worstCondition();
    v.treatment = treatmentFor(v.diagnosis, v.worstLevel);

    // If the patient has had a birthday since their last visit, the stored key
    // still has the old age. Name + date of birth still find the same entry (the
    // age is not part of the key); refresh the stored copy so the history card
    // shows the current age. The sorted index is updated with a B-Tree delete
    // and insert.
    if (const PersonKey* old = history_.storedKey(p.key())) {
        if (old->age() != p.age()) {
            history_.refreshKey(p.key());
            historyIndex_.remove(p.key());
            historyIndex_.insert(p.key(), true);
        }
    }
    VisitStack& stack = history_.getOrInsert(p.key());
    historyIndex_.insert(p.key(), true);   // no-op if the key is already indexed
    if (!stack.empty()) {
        // Back within the follow-up window: a new entry is pushed on top that
        // points at the earlier one. The earlier entry is left as it was.
        const Visit& last = stack.peek();
        if (simtime::parseDate(v.date) - simtime::parseDate(last.date) <= kFollowUpWindowDays) {
            v.followUpOf = last.date;
            ++followUps_;
        }
    }
    stack.push(std::move(v));
    ++visitCount_;
}

// Step 2: shifts that end, then shifts that start.
void Hospital::changeShifts() {
    for (Doctor* d : scheduler_.shiftsEndingBy(tick_)) goOffDuty(d);
    for (Doctor* d : scheduler_.shiftsStartingBy(tick_)) goOnDuty(d);
}

void Hospital::goOnDuty(Doctor* d) {
    d->setOnDuty(true);
    doctorTree_.insert(d->key(), d);
    if (!d->isBusy()) available_.push(d);
    logEvent(doctorName(*d) + " started their shift (" + (d->worksAllDay() ? "24 hours" : d->shiftString()) +
             "). Inserted into the doctor B-Tree and the available pool.");
}

void Hospital::goOffDuty(Doctor* d) {
    d->setOnDuty(false);
    doctorTree_.remove(d->key());
    // Any entry for d still in available_ is now stale and will be skipped.
    const double done = d->fractionDone();
    if (Patient* p = d->stopTreatment()) {
        p->returnToQueue(tick_, done);
        pushTriage(p);
        ++handoffs_;
        logEvent(doctorName(*d) + "'s shift ended during " + p->name() + "'s treatment (" +
                 std::to_string(static_cast<int>(done * 100 + 0.5)) +
                 "% done). Handed back to triage at level " + std::to_string(p->condition()) +
                 " for the next available doctor.");
    } else {
        logEvent(doctorName(*d) + " ended their shift. Deleted from the doctor B-Tree.");
    }
}

// Step 3: arrivals.
void Hospital::admitArrivals() {
    int arrivedNow = 0;

    // A check-in is held back only if the same person is still in the
    // hospital from an earlier visit (the B-Tree keys must stay unique).
    std::vector<Patient*> stillHeld;
    for (Patient* p : heldBack_) {
        if (patientTree_.contains(p->key())) {
            stillHeld.push_back(p);
        } else {
            admit(p);
            ++arrivedNow;
        }
    }
    heldBack_.swap(stillHeld);

    while (nextArrival_ < patients_.size() && patients_[nextArrival_]->arrivalTick() <= tick_) {
        Patient* p = patients_[nextArrival_++].get();
        if (patientTree_.contains(p->key())) {
            heldBack_.push_back(p);
            logEvent(p->name() + " is back but still checked in from an earlier visit; the new visit starts when "
                                 "that one ends.");
            continue;
        }
        admit(p);
        ++arrivedNow;
    }
    if (arrivedNow > 1) logEvent(std::to_string(arrivedNow) + " patients arrived at the same time.");
}

void Hospital::admit(Patient* p) {
    p->admit(tick_);
    patientTree_.insert(p->key(), p);
    pushTriage(p);
    logEvent("Arrived: " + describe(*p) + ", " + toString(p->declineRate()) + " decline" +
             (p->isCritical() ? " - CRITICAL on arrival" : "") + ".");
    // Hash lookup by name + date of birth: have we seen them before?
    if (const VisitStack* stack = history_.find(p->key())) {
        if (!stack->empty()) {
            p->markReturning();
            ++returningPatients_;
            logEvent("Returning patient: " + p->name() + " has " + plural(stack->size(), "earlier visit") +
                     ". Latest: " + describeVisit(stack->peek()) + ".");
        }
    }
}

// Step 4: deterioration and time limits for everyone still waiting.
void Hospital::updateWaitingPatients() {
    // Walk the active patient B-Tree: it holds exactly the people in the hospital.
    std::vector<Patient*> waiting;
    patientTree_.forEach([&](const PersonKey&, Patient* p) {
        if (p->status() == PatientStatus::Waiting) waiting.push_back(p);
    });

    for (Patient* p : waiting) {
        if (p->isCritical()) continue;
        if (p->ticksWaited(tick_) >= p->criticalLimitTicks()) {
            p->becomeCritical();
            pushTriage(p);   // the old entry is now stale and will be skipped
            logEvent("CRITICAL: " + p->name() + " was not seen within " +
                     simtime::formatDuration(p->criticalLimitTicks()) + " and is now level 10.");
            continue;
        }
        if (p->declinesAt(tick_)) {
            const int before = p->condition();
            p->worsen();
            ++deteriorations_;
            pushTriage(p);   // new entry at the new level; the old one goes stale
            std::string text = "Worse: " + p->name() + " (" + toString(p->declineRate()) + " decline) went from level " +
                               std::to_string(before) + " to " + std::to_string(p->condition()) + ".";
            if (p->isCritical()) text = "CRITICAL: " + p->name() + " got worse while waiting and is now level 10.";
            logEvent(text);
        }
    }
}

// Step 5: the best available doctor takes the most urgent patient, and so on.
void Hospital::assignDoctors() {
    while (true) {
        Doctor* d = topAvailableDoctor();
        if (!d) break;                     // nobody free
        Patient* p = popNextPatient();
        if (!p) break;                     // nobody waiting (d stays in the pool)
        available_.pop();

        const int ticks = d->treatmentTicksFor(*p);
        d->beginTreatment(p, ticks);
        p->startTreatment(d, tick_);
        logEvent(doctorName(*d) + " (skill " + std::to_string(d->skill()) + ") is seeing " + describe(*p) +
                 ", about " + simtime::formatDuration(ticks) + ". Waited " +
                 simtime::formatDuration(p->ticksWaited(tick_)) + ".");

        // Open the chart: peek at the top of the history stack.
        if (const VisitStack* stack = history_.find(p->key()))
            if (!stack->empty())
                logEvent(doctorName(*d) + " opened " + p->name() + "'s chart. Last visit: " +
                         describeVisit(stack->peek()) + ".");
    }
}

Doctor* Hospital::topAvailableDoctor() {
    while (!available_.empty() && !isAvailable(available_.top())) available_.pop();   // drop stale entries
    return available_.empty() ? nullptr : available_.top();
}

std::vector<const Doctor*> Hospital::availableDoctorsInPriorityOrder() const {
    auto copy = available_;   // pop from a copy so the real pool is untouched
    std::vector<const Doctor*> order;
    std::unordered_set<const Doctor*> seen;
    while (!copy.empty()) {
        Doctor* d = copy.top();
        copy.pop();
        if (isAvailable(d) && seen.insert(d).second) order.push_back(d);
    }
    return order;
}

// ---------------------------------------------------------------------------
// Triage priority queue
// ---------------------------------------------------------------------------

void Hospital::pushTriage(Patient* patient) {
    triage_.push(TriageEntry{patient->condition(), patient->arrivalTick(), triageCounter_++, patient});
}

// An entry is current only if the patient is still waiting at exactly the
// level saved in the entry. Anything else (discharged, being treated, or the
// level changed since) is stale.
bool Hospital::isCurrent(const TriageEntry& entry) {
    return entry.patient->status() == PatientStatus::Waiting && entry.patient->condition() == entry.condition;
}

Patient* Hospital::popNextPatient() {
    while (!triage_.empty()) {
        TriageEntry top = triage_.top();
        triage_.pop();
        if (isCurrent(top)) return top.patient;   // stale entries are simply dropped
    }
    return nullptr;
}

std::vector<const Patient*> Hospital::waitingInPriorityOrder() const {
    // Pop from a copy so the real queue is untouched.
    auto copy = triage_;
    std::vector<const Patient*> order;
    std::unordered_set<const Patient*> seen;
    while (!copy.empty()) {
        TriageEntry top = copy.top();
        copy.pop();
        if (isCurrent(top) && seen.insert(top.patient).second) order.push_back(top.patient);
    }
    return order;
}

// ---------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------

HospitalStats Hospital::stats() const {
    HospitalStats s;
    long long totalWait = 0;
    int started = 0;
    for (const auto& p : patients_) {
        switch (p->status()) {
            case PatientStatus::NotArrived: ++s.notYetArrived; break;
            case PatientStatus::Waiting: ++s.waiting; break;
            case PatientStatus::InTreatment: ++s.inTreatment; break;
            case PatientStatus::Discharged: ++s.discharged; break;
        }
        if (p->wentCritical()) ++s.wentCritical;
        if (p->treatmentStartTick() >= 0) {
            totalWait += p->ticksWaited(tick_);
            ++started;
        }
    }
    s.averageWaitTicks = started ? static_cast<double>(totalWait) / started : 0.0;
    for (const auto& d : doctors_)
        if (d->onDuty()) ++s.doctorsOnDuty;
    s.deteriorations = deteriorations_;
    s.handoffs = handoffs_;
    s.returningPatients = returningPatients_;
    s.followUps = followUps_;
    s.historyPatients = history_.size();
    s.historyVisits = visitCount_;
    return s;
}

bool Hospital::parseKey(const std::string& text, PersonKey* key, std::string* error) {
    std::vector<std::string> parts;
    std::stringstream ss(text);
    std::string part;
    while (std::getline(ss, part, ',')) parts.push_back(trim(part));
    // "name, YYYY-MM-DD" or "name, age, YYYY-MM-DD". The age is optional and
    // is not used to match: the key is name + date of birth.
    if (parts.size() == 2 && !parts[0].empty() && !parts[1].empty()) {
        *key = PersonKey(parts[0], PersonKey::kUnknownAge, parts[1]);
        return true;
    }
    if (parts.size() != 3 || parts[0].empty()) {
        if (error) *error = "Use: name, YYYY-MM-DD (or name, age, YYYY-MM-DD)";
        return false;
    }
    int age = 0;
    try {
        std::size_t used = 0;
        age = std::stoi(parts[1], &used);
        if (used != parts[1].size()) throw std::invalid_argument("age");
    } catch (const std::exception&) {
        if (error) *error = "Age must be a number.";
        return false;
    }
    *key = PersonKey(parts[0], age, parts[2]);
    return true;
}

LookupResult Hospital::lookup(const std::string& rawQuery) const {
    LookupResult r;
    r.query = rawQuery;
    std::string query = trim(rawQuery);
    std::string lower = toLower(query);
    if (lower.rfind("dr.", 0) == 0) query = trim(query.substr(3));
    else if (lower.rfind("dr ", 0) == 0) query = trim(query.substr(3));

    if (query.empty()) {
        r.message = "Type a name, or: name, YYYY-MM-DD";
        return r;
    }

    if (query.find(',') == std::string::npos) {
        // Name prefix: an in-order range search over each B-Tree...
        auto range = PersonKey::prefixRange(query);
        patientTree_.rangeSearch(range.first, range.second,
                                 [&](const PersonKey&, Patient* p) { r.patients.push_back(p); });
        doctorTree_.rangeSearch(range.first, range.second,
                                [&](const PersonKey&, Doctor* d) { r.doctors.push_back(d); });
        // ...and over the sorted history index (a hash table has no order),
        // then one O(1) hash lookup per matching key. Results come out sorted.
        historyIndex_.rangeSearch(range.first, range.second, [&](const PersonKey& k, bool) {
            if (const VisitStack* visits = history_.find(k)) r.histories.push_back({k, visits});
        });
        r.ok = true;
        r.message = std::to_string(r.patients.size() + r.doctors.size()) + " in the hospital, " +
                    std::to_string(r.histories.size()) + " with history, for \"" + query + "\"";
        return r;
    }

    PersonKey key;
    if (!parseKey(query, &key, &r.message)) return r;

    // Exact key: a normal search in each B-Tree, and one hash lookup.
    r.exact = true;
    r.ok = true;
    if (Patient* const* p = patientTree_.search(key, &r.patientNodesVisited)) r.patients.push_back(*p);
    if (Doctor* const* d = doctorTree_.search(key, &r.doctorNodesVisited)) r.doctors.push_back(*d);
    if (const VisitStack* visits = history_.find(key, &r.historyKeysCompared)) {
        // Show the key as stored (with the person's recorded age), not as typed.
        const PersonKey* stored = history_.storedKey(key);
        r.histories.push_back({stored ? *stored : key, visits});
    }
    // Use the stored details in messages too (the query may have no age).
    if (!r.patients.empty()) key = r.patients.front()->key();
    else if (!r.doctors.empty()) key = r.doctors.front()->key();
    else if (!r.histories.empty()) key = r.histories.front().key;
    else
        for (const auto& d : doctors_)
            if (d->key() == key) key = d->key();
    // Off-duty doctors are not in the doctor B-Tree; say so instead of "not found".
    bool offDutyDoctor = false;
    if (r.doctors.empty())
        for (const auto& d : doctors_)
            if (d->key() == key) offDutyDoctor = true;
    if (offDutyDoctor && r.patients.empty() && r.histories.empty())
        r.message = "Dr. " + key.name() + " is off duty (not in the doctor B-Tree).";
    else if (r.patients.empty() && r.doctors.empty() && r.histories.empty())
        r.message = "Not found: " + key.toString();
    else if (r.patients.empty() && r.doctors.empty())
        r.message = "Not in the hospital now; history found.";
    else
        r.message = "Found " + key.toString();
    return r;
}

bool Hospital::addFollowUp(const std::string& keyText, const std::string& note, std::string* message) {
    PersonKey key;
    std::string error;
    if (!parseKey(keyText, &key, &error)) {
        if (message) *message = error;
        return false;
    }
    if (trim(note).empty()) {
        if (message) *message = "The follow-up note is empty.";
        return false;
    }
    VisitStack* stack = history_.find(key);
    if (!stack || stack->empty()) {
        if (message) *message = "No history for " + key.toString();
        return false;
    }
    if (const PersonKey* stored = history_.storedKey(key)) key = *stored;   // fill in the age
    const Visit& last = stack->peek();
    Visit v;
    v.date = simtime::formatDate(tick_);
    v.time = simtime::formatHHMM(simtime::minuteOfDay(tick_));
    v.diagnosis = last.diagnosis;
    v.treatment = trim(note);
    v.doctor = last.doctor;
    v.followUpOf = last.date;
    stack->push(std::move(v));   // new entry on top; the old one is not edited
    ++visitCount_;
    ++followUps_;
    logEvent("Follow-up added for " + key.toString() + ": " + trim(note) + " (now " +
             plural(stack->size(), "visit") + ").");
    if (message) *message = "Follow-up pushed onto " + key.toString() + "'s history.";
    return true;
}

void Hospital::logEvent(const std::string& text) {
    log_.push_back("[" + simtime::formatClock(tick_) + "] " + text);
    while (log_.size() > kMaxLogLines) log_.pop_front();
}
