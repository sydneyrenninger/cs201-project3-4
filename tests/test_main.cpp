// test_main.cpp
//
// Contributors:
//   Each member wrote the tests for their own part:
//     Sydney Renninger - B-Tree delete tests on both the patient and doctor trees
//     Sameeksha Sharma - deterioration and triage tests
//     Anh Thu Nguyen - shift scheduling, skill matching and handoff tests
//     Long Huynh - hash table, stack, history and follow-up tests
//
// Self-contained tests for the B-Tree (insert, search, delete), the history
// hash table and stacks, deterioration, shift scheduling and the simulation
// rules. Build and run with:  make test
#include <algorithm>
#include <set>
#include <cmath>
#include <iostream>
#include <map>
#include <random>
#include <string>
#include <vector>

#include "BTree.h"
#include "DataLoader.h"
#include "HashTable.h"
#include "Hospital.h"
#include "Stack.h"

namespace {

int failures = 0;
int checks = 0;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        ++checks;                                                                         \
        if (!(cond)) {                                                                    \
            ++failures;                                                                   \
            std::cerr << "FAILED: " #cond << "  (" << __FILE__ << ":" << __LINE__ << ")\n"; \
        }                                                                                 \
    } while (0)

// Inserts n shuffled keys into a tree of minimum degree T and checks that
// every B-Tree property holds after each insert.
template <int T>
void testBTreeRandom(int n, unsigned seed) {
    BTree<int, int, T> tree;
    std::vector<int> keys(n);
    for (int i = 0; i < n; ++i) keys[i] = i * 2;   // even numbers only, so odd ones are "missing"
    std::shuffle(keys.begin(), keys.end(), std::mt19937(seed));

    bool alwaysValid = true;
    std::string why;
    for (int k : keys) {
        CHECK(tree.insert(k, k * 10));
        if (!tree.validate(&why)) alwaysValid = false;
    }
    if (!alwaysValid) std::cerr << "  t=" << T << " invariant broken: " << why << '\n';
    CHECK(alwaysValid);
    CHECK(tree.size() == static_cast<std::size_t>(n));

    bool allFound = true, noneExtra = true;
    for (int i = 0; i < n; ++i) {
        const int* v = tree.search(i * 2);
        if (!v || *v != i * 20) allFound = false;
        if (tree.search(i * 2 + 1)) noneExtra = false;
    }
    CHECK(allFound);
    CHECK(noneExtra);

    // In-order traversal is sorted.
    std::vector<int> inorder;
    tree.forEach([&](int k, int) { inorder.push_back(k); });
    CHECK(std::is_sorted(inorder.begin(), inorder.end()));
    CHECK(inorder.size() == static_cast<std::size_t>(n));

    // Range search returns exactly the keys in [lo, hi].
    std::vector<int> range;
    tree.rangeSearch(101, 301, [&](int k, int) { range.push_back(k); });
    std::vector<int> expected;
    for (int k = 102; k <= 300 && k < 2 * n; k += 2) expected.push_back(k);
    CHECK(range == expected);

    // Height stays logarithmic: h <= log_t((n+1)/2) + 1.
    double bound = std::log((n + 1) / 2.0) / std::log(static_cast<double>(T)) + 1.0;
    CHECK(tree.height() <= static_cast<int>(bound) + 1);
}

void testBTreeBasics() {
    BTree<int, std::string, 2> tree;
    CHECK(tree.empty());
    CHECK(tree.search(5) == nullptr);
    CHECK(tree.height() == 1);
    CHECK(tree.insert(5, "five"));
    CHECK(!tree.insert(5, "FIVE"));   // duplicate key replaces the value
    CHECK(tree.size() == 1);
    CHECK(*tree.search(5) == "FIVE");

    // Sequential inserts are the classic worst case for unbalanced trees.
    for (int i = 0; i < 1000; ++i) tree.insert(i, std::to_string(i));
    CHECK(tree.validate());
    int visited = 0;
    CHECK(tree.search(999, &visited) != nullptr);
    CHECK(visited <= tree.height());
}

void testPersonKey() {
    PersonKey a("Sam Lee", 34, "1992-02-14");
    PersonKey b("Sam Lee", 34, "1991-12-30");
    PersonKey c("sam lee", 34, "1992-02-14");
    CHECK(a != b);               // same name and age, different dob
    CHECK(b < a);                // ordered by dob as the last field
    CHECK(a == c);               // names compare without case
    auto range = PersonKey::prefixRange("Sam");
    CHECK(range.first < a && a < range.second);
    CHECK(!(PersonKey("Samuel Price", 69, "1957-12-24") < range.first));
    CHECK(PersonKey("Sarah", 1, "2000-01-01") < range.first || range.second < PersonKey("Sarah", 1, "2000-01-01"));
    // The age is not part of the key: the same person a year older is equal.
    PersonKey older("Sam Lee", 35, "1992-02-14");
    CHECK(a == older && !(a < older) && !(older < a));
    CHECK(PersonKey("Sam Lee", PersonKey::kUnknownAge, "1992-02-14").toString() == "Sam Lee, 1992-02-14");
}

void testDoctorShifts() {
    Doctor day("A", 40, "1986-01-01", 5, 6 * 60, 14 * 60);
    Doctor night("B", 40, "1986-01-02", 5, 22 * 60, 6 * 60);
    CHECK(day.isOnShift(6 * 60));
    CHECK(!day.isOnShift(14 * 60));
    CHECK(!day.isOnShift(3 * 60));
    CHECK(night.isOnShift(23 * 60));
    CHECK(night.isOnShift(2 * 60));
    CHECK(!night.isOnShift(12 * 60));

    Doctor expert("C", 40, "1986-01-03", 10, 0, 0);
    Doctor junior("D", 40, "1986-01-04", 2, 0, 0);
    Patient sick("P", 30, "1996-01-01", 9, "x", 0, 4);
    CHECK(expert.treatmentTicksFor(sick) < junior.treatmentTicksFor(sick));
}

std::unique_ptr<Doctor> doc(const std::string& name, int skill, int startHour, int endHour) {
    return std::unique_ptr<Doctor>(new Doctor(name, 40, "1986-01-01", skill, startHour * 60, endHour * 60));
}

std::unique_ptr<Patient> pat(const std::string& name, int condition, int arrivalTick, int limitTicks,
                             DeclineRate rate = DeclineRate::Slow) {
    return std::unique_ptr<Patient>(
        new Patient(name, 30, "1996-01-01", condition, "test", arrivalTick, limitTicks, rate));
}

const Doctor* findDoctor(const Hospital& h, const std::string& name) {
    for (const auto& d : h.doctors())
        if (d->name() == name) return d.get();
    return nullptr;
}

// ===========================================================================
// Addition 1: B-Tree delete
// ===========================================================================

void testBTreeDeleteBasics() {
    BTree<int, int, 2> tree;
    CHECK(!tree.remove(1));            // empty tree
    CHECK(tree.insert(1, 10));
    CHECK(tree.remove(1));
    CHECK(tree.empty() && tree.height() == 1 && tree.search(1) == nullptr);
    CHECK(!tree.remove(1));            // already gone
    CHECK(tree.insert(1, 11));         // can be inserted again
    CHECK(*tree.search(1) == 11);

    // Build a tree of height 3+, then delete everything in order.
    for (int i = 0; i < 100; ++i) tree.insert(i, i);
    CHECK(tree.height() >= 3);
    bool valid = true;
    for (int i = 0; i < 100; ++i) {
        if (!tree.remove(i)) valid = false;
        if (!tree.validate()) valid = false;
        if (tree.contains(i)) valid = false;
        if (i + 1 < 100 && !tree.contains(i + 1)) valid = false;
    }
    CHECK(valid);
    CHECK(tree.empty() && tree.height() == 1 && tree.nodeCount() == 1);
    const auto& st = tree.deleteStats();
    CHECK(st.deletes == 101);
    CHECK(st.fromLeaf + st.fromInternal == st.deletes);
    CHECK(st.rootShrinks >= 2);   // the height went from 3+ back to 1
}

// Random inserts and deletes, checked against std::map, with every B-Tree
// rule checked after every operation.
template <int T>
void testBTreeDeleteRandom(int ops, unsigned seed) {
    BTree<int, int, T> tree;
    std::map<int, int> model;
    std::mt19937 rng(seed);
    bool agrees = true, valid = true;
    std::string why;
    for (int i = 0; i < ops; ++i) {
        const int k = static_cast<int>(rng() % 500);
        if (rng() % 2) {
            if (tree.insert(k, k * 3) != model.insert({k, k * 3}).second) agrees = false;
        } else {
            if (tree.remove(k) != (model.erase(k) == 1)) agrees = false;
        }
        if (!tree.validate(&why)) valid = false;
        if (tree.size() != model.size()) agrees = false;
    }
    if (!valid) std::cerr << "  t=" << T << " invariant broken after delete: " << why << '\n';
    CHECK(agrees);
    CHECK(valid);

    // Same contents in the same order.
    std::vector<int> fromTree, fromModel;
    tree.forEach([&](int k, int) { fromTree.push_back(k); });
    for (const auto& kv : model) fromModel.push_back(kv.first);
    CHECK(fromTree == fromModel);

    // Every delete case happened at least once.
    const auto& st = tree.deleteStats();
    CHECK(st.fromLeaf > 0);
    CHECK(st.fromInternal > 0);
    CHECK(st.borrows > 0);
    CHECK(st.merges > 0);
    CHECK(st.rootShrinks > 0);

    for (const auto& kv : model) tree.remove(kv.first);
    CHECK(tree.empty() && tree.validate() && tree.height() == 1);
}

// ===========================================================================
// Addition 4: hash table, stack, visit history
// ===========================================================================

struct ConstantHash {   // every key in one bucket: tests the chaining
    std::size_t operator()(int) const { return 7; }
};

void testHashTable() {
    HashTable<int, std::string> table;
    CHECK(table.empty() && table.find(5) == nullptr);
    for (int i = 0; i < 1000; ++i) CHECK(table.insert(i, std::to_string(i)));
    CHECK(!table.insert(5, "again"));   // no duplicates
    CHECK(table.size() == 1000);
    CHECK(table.rehashCount() > 0);
    CHECK((table.loadFactor() <= HashTable<int, std::string>::kMaxLoadFactor));
    bool allFound = true;
    for (int i = 0; i < 1000; ++i) {
        const std::string* v = table.find(i);
        if (!v || *v != std::to_string(i)) allFound = false;
    }
    CHECK(allFound);
    for (int i = 0; i < 1000; i += 2) CHECK(table.erase(i));
    CHECK(!table.erase(0));
    CHECK(table.size() == 500);
    CHECK(table.find(2) == nullptr && table.find(3) != nullptr);
    table.getOrInsert(2) = "two";
    CHECK(*table.find(2) == "two");

    HashTable<int, int, ConstantHash> chained;
    for (int i = 0; i < 50; ++i) chained.insert(i, i * i);
    CHECK(chained.usedBuckets() == 1 && chained.longestChain() == 50);
    int compared = 0;
    CHECK(chained.find(49, &compared) != nullptr && *chained.find(49) == 49 * 49);
    CHECK(compared >= 1 && compared <= 50);
    CHECK(chained.erase(10) && chained.find(10) == nullptr && chained.size() == 49);
}

void testPersonKeyHash() {
    PersonKeyHash h;
    PersonKey a("Sam Lee", 34, "1992-02-14");
    PersonKey b("SAM LEE", 34, "1992-02-14");
    PersonKey c("Sam Lee", 34, "1991-12-30");
    CHECK(a == b && h(a) == h(b));   // equal keys must hash the same
    CHECK(h(a) != h(c));
    HistoryTable table;
    table.getOrInsert(a).push(Visit{"2026-11-16", "", "x", "y", "", -1, -1, ""});
    CHECK(table.find(b) != nullptr);   // found with different capitalisation
    CHECK(table.find(c) == nullptr);
    // A birthday does not change the hash, so the history is still found.
    PersonKey older("Sam Lee", 35, "1992-02-14");
    CHECK(h(older) == h(a) && table.find(older) != nullptr);
    CHECK(table.storedKey(older) && table.storedKey(older)->age() == 34);
    CHECK(table.refreshKey(older) && table.storedKey(a)->age() == 35);
    CHECK(table.size() == 1);
}

// A patient whose history was recorded at age 33 comes back at 34 (they had
// a birthday). The hash lookup must still find their earlier visits, the
// visit must go onto the same stack, and the stored age must be updated.
void testReturningAfterBirthday() {
    std::vector<std::unique_ptr<Doctor>> doctors;
    doctors.push_back(doc("Patel", 9, 0, 0));
    std::vector<std::unique_ptr<Patient>> patients;
    patients.push_back(std::unique_ptr<Patient>(
        new Patient("Sam Lee", 34, "1992-02-14", 4, "Allergic rash", 0, 8, DeclineRate::Stable)));
    std::vector<HistoryRecord> history;
    history.push_back({PersonKey("Sam Lee", 33, "1992-02-14"),
                       Visit{"2025-12-01", "09:00", "Bee sting", "Antihistamine", "Okafor", -1, -1, ""}});
    Hospital h(std::move(doctors), std::move(patients), 0, std::move(history));
    CHECK(h.patients()[0]->isReturning());   // found despite the new age
    h.advance(20);
    CHECK(h.finished());
    CHECK(h.history().size() == 1);          // one person, not two
    const VisitStack* stack = h.history().find(PersonKey("Sam Lee", 34, "1992-02-14"));
    CHECK(stack && stack->size() == 2);
    const PersonKey* stored = h.history().storedKey(PersonKey("Sam Lee", 0, "1992-02-14"));
    CHECK(stored && stored->age() == 34);    // the card shows the current age
    // Lookups work with or without an age, and with the old age.
    for (const char* q : {"Sam Lee, 1992-02-14", "sam lee, 34, 1992-02-14", "Sam Lee, 33, 1992-02-14"}) {
        LookupResult r = h.lookup(q);
        CHECK(r.exact && r.histories.size() == 1 && r.histories[0].key.age() == 34);
    }
    LookupResult byPrefix = h.lookup("Sam");
    CHECK(byPrefix.histories.size() == 1 && byPrefix.histories[0].key.age() == 34);   // index refreshed
}

void testStack() {
    Stack<int> st;
    CHECK(st.empty());
    bool threw = false;
    try { st.peek(); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);
    st.push(1);
    st.push(2);
    st.push(3);
    CHECK(st.size() == 3 && st.peek() == 3);   // the last push is on top
    CHECK(st.fromTop(0) == 3 && st.fromTop(1) == 2 && st.fromTop(2) == 1);
    st.pop();
    CHECK(st.peek() == 2 && st.size() == 2);
}

void testDates() {
    CHECK(simtime::formatDate(0) == "2026-11-16");
    CHECK(simtime::formatDate(simtime::kTicksPerDay - 1) == "2026-11-16");
    CHECK(simtime::formatDate(simtime::kTicksPerDay) == "2026-11-17");
    CHECK(simtime::formatDate(15 * simtime::kTicksPerDay) == "2026-12-01");
    CHECK(simtime::formatDate(46 * simtime::kTicksPerDay) == "2027-01-01");
    CHECK(simtime::parseDate("2026-12-01") - simtime::parseDate("2026-11-16") == 15);
    CHECK(simtime::parseDate("1970-01-01") == 0);
}

void testTreatmentText() {
    CHECK(treatmentFor("Car accident - fractured arm", 6).find("cast") != std::string::npos);
    CHECK(treatmentFor("Chest pain", 10).find("ICU") != std::string::npos);
    CHECK(treatmentFor("Something new", 1) == "Examined and treated; sent home with care advice");
}

// The proposal's example: Sam Lee is discharged, is deleted from the patient
// B-Tree (search says "not found"), but the visit is still in the history.
void testDischargeMovesToHistory() {
    std::vector<std::unique_ptr<Doctor>> doctors;
    doctors.push_back(doc("Patel", 9, 0, 0));
    std::vector<std::unique_ptr<Patient>> patients;
    patients.push_back(std::unique_ptr<Patient>(
        new Patient("Sam Lee", 34, "1992-02-14", 6, "Broken wrist", 0, 8, DeclineRate::Stable)));
    Hospital h(std::move(doctors), std::move(patients), 0);
    const PersonKey sam("Sam Lee", 34, "1992-02-14");

    CHECK(h.patientTree().contains(sam));
    h.advance(20);
    CHECK(h.finished());
    CHECK(!h.patientTree().contains(sam));    // deleted from the active B-Tree
    CHECK(h.patientTree().empty() && h.patientTree().validate());

    LookupResult r = h.lookup("Sam Lee, 34, 1992-02-14");
    CHECK(r.exact && r.patients.empty());     // not in the hospital
    CHECK(r.histories.size() == 1);
    CHECK(r.histories.size() == 1 && r.histories[0].visits->size() == 1);
    if (r.histories.size() == 1 && !r.histories[0].visits->empty()) {
        const Visit& v = r.histories[0].visits->peek();
        CHECK(v.diagnosis == "Broken wrist");
        CHECK(v.date == "2026-11-16");
        CHECK(v.doctor == "Patel");
        CHECK(v.treatment.find("cast") != std::string::npos);
        CHECK(v.followUpOf.empty());
    }
    CHECK(h.stats().historyVisits == 1);
}

// A patient with history from history.csv comes in twice. Every visit is
// pushed on top; the top is always the most recent; the second visit is a
// follow-up of the first; older entries are never changed.
void testReturningPatient() {
    std::vector<std::unique_ptr<Doctor>> doctors;
    doctors.push_back(doc("Patel", 9, 0, 0));
    std::vector<std::unique_ptr<Patient>> patients;
    patients.push_back(std::unique_ptr<Patient>(
        new Patient("Robert Chen", 67, "1959-04-22", 5, "Chest pain", 0, 8, DeclineRate::Stable)));
    patients.push_back(std::unique_ptr<Patient>(new Patient("Robert Chen", 67, "1959-04-22", 4, "Chest pain",
                                                             simtime::kTicksPerDay + 40, 8, DeclineRate::Stable)));
    std::vector<HistoryRecord> history;
    PersonKey robert("Robert Chen", 67, "1959-04-22");
    history.push_back({robert, Visit{"2026-10-02", "15:00", "High blood pressure", "Medication", "Okafor", -1, -1, ""}});
    history.push_back({robert, Visit{"2026-08-14", "10:30", "Chest pain", "Beta blocker", "Patel", -1, -1, ""}});
    Hospital h(std::move(doctors), std::move(patients), 0, std::move(history));

    // History was imported oldest first, so the newest record is on top.
    const VisitStack* stack = h.history().find(robert);
    CHECK(stack && stack->size() == 2 && stack->peek().date == "2026-10-02");
    CHECK(h.patients()[0]->isReturning());
    CHECK(h.stats().returningPatients == 1);

    h.advance(2 * simtime::kTicksPerDay);
    CHECK(h.finished());
    stack = h.history().find(robert);
    CHECK(stack && stack->size() == 4);
    if (stack && stack->size() == 4) {
        CHECK(stack->fromTop(0).date == "2026-11-17");          // the latest visit is on top
        CHECK(stack->fromTop(0).followUpOf == "2026-11-16");    // within 30 days: follow-up
        CHECK(stack->fromTop(1).date == "2026-11-16");
        CHECK(stack->fromTop(1).followUpOf.empty());            // 45 days after 2026-10-02: a new visit
        CHECK(stack->fromTop(3).treatment == "Beta blocker");   // the oldest is untouched
    }
    CHECK(h.patients()[1]->isReturning());
    CHECK(h.stats().returningPatients == 2);
}

void testFollowUpNote() {
    std::vector<std::unique_ptr<Doctor>> doctors;
    doctors.push_back(doc("Patel", 9, 0, 0));
    std::vector<std::unique_ptr<Patient>> patients;
    patients.push_back(std::unique_ptr<Patient>(
        new Patient("Ava Reed", 46, "1980-09-09", 3, "Anxiety attack", 0, 8, DeclineRate::Stable)));
    Hospital h(std::move(doctors), std::move(patients), 0);
    h.advance(10);
    std::string msg;
    CHECK(!h.addFollowUp("Nobody, 1, 2000-01-01", "note", &msg));   // no history
    CHECK(!h.addFollowUp("Ava Reed, 46", "note", &msg));            // bad key
    CHECK(!h.addFollowUp("Ava Reed, 46, 1980-09-09", "  ", &msg));  // empty note
    const std::string before = h.history().find(PersonKey("Ava Reed", 46, "1980-09-09"))->peek().treatment;
    CHECK(h.addFollowUp("ava reed, 46, 1980-09-09", "Dose changed to 10 mg", &msg));
    const VisitStack* s = h.history().find(PersonKey("Ava Reed", 46, "1980-09-09"));
    CHECK(s && s->size() == 2);
    if (s && s->size() == 2) {
        CHECK(s->peek().treatment == "Dose changed to 10 mg");
        CHECK(s->peek().diagnosis == "Anxiety attack");
        CHECK(!s->peek().followUpOf.empty());
        CHECK(s->fromTop(1).treatment == before);   // the old entry is not edited
    }
}

// Same person checks in again while still in the hospital: the new visit
// waits until the first one ends (B-Tree keys must stay unique).
void testSamePersonHeldBack() {
    std::vector<std::unique_ptr<Doctor>> doctors;
    doctors.push_back(doc("Slow", 1, 0, 0));
    std::vector<std::unique_ptr<Patient>> patients;
    patients.push_back(std::unique_ptr<Patient>(new Patient("Leo Rossi", 12, "2014-03-08", 6, "Sprained wrist", 0, 8,
                                                            DeclineRate::Stable)));
    patients.push_back(std::unique_ptr<Patient>(new Patient("Leo Rossi", 12, "2014-03-08", 2, "Sprained wrist", 1, 8,
                                                            DeclineRate::Stable)));
    Hospital h(std::move(doctors), std::move(patients), 0);
    h.advance(1);
    CHECK(h.patientTree().size() == 1);
    CHECK(h.patients()[1]->status() == PatientStatus::NotArrived);
    h.advance(40);
    CHECK(h.finished());
    const VisitStack* s = h.history().find(PersonKey("Leo Rossi", 12, "2014-03-08"));
    CHECK(s && s->size() == 2);
}

// ===========================================================================
// Addition 2: triage and deterioration
// ===========================================================================

void testTriageAndCritical() {
    // One slow doctor who is busy with "First" for a long time, so the others wait.
    std::vector<std::unique_ptr<Doctor>> doctors;
    doctors.push_back(doc("Solo", 2, 0, 0));   // always on duty
    std::vector<std::unique_ptr<Patient>> patients;
    patients.push_back(pat("First", 10, 0, 1));    // taken immediately
    patients.push_back(pat("Low", 3, 0, 2));       // will hit its time limit after 2 ticks
    patients.push_back(pat("Mid", 6, 0, 100));
    Hospital h(std::move(doctors), std::move(patients), 0);

    auto waiting = h.waitingInPriorityOrder();
    CHECK(waiting.size() == 2);
    CHECK(waiting.size() == 2 && waiting[0]->name() == "Mid");   // higher level goes first

    h.advance(2);   // "Low" waits 2 ticks -> critical, jumps ahead of "Mid"
    waiting = h.waitingInPriorityOrder();
    CHECK(!waiting.empty() && waiting[0]->name() == "Low");
    CHECK(!waiting.empty() && waiting[0]->condition() == Patient::kCritical);
    CHECK(h.stats().wentCritical == 1);

    h.advance(80);
    CHECK(h.finished());
}

// The proposal's example: A arrives at level 4 and declines fast; after 3
// ticks A is level 7. B arrives at level 5. A is now seen before B.
void testDeterioration() {
    std::vector<std::unique_ptr<Doctor>> doctors;
    doctors.push_back(doc("Later", 5, 20, 21));   // nobody can treat anyone yet
    std::vector<std::unique_ptr<Patient>> patients;
    patients.push_back(pat("A", 4, 0, 100, DeclineRate::Fast));
    patients.push_back(pat("B", 5, 3, 100, DeclineRate::Stable));
    patients.push_back(pat("SlowOne", 3, 0, 100, DeclineRate::Slow));
    patients.push_back(pat("Steady", 2, 0, 1000, DeclineRate::Stable));   // stable: never gets worse
    patients.push_back(pat("StableLimit", 1, 0, 6, DeclineRate::Stable));  // ...but still has a time limit
    Hospital h(std::move(doctors), std::move(patients), 0);
    const Patient& a = *h.patients()[0];

    CHECK(a.condition() == 4);
    h.advance(1);
    CHECK(a.condition() == 5);
    h.advance(2);
    CHECK(a.condition() == 7);   // 4 -> 5 -> 6 -> 7
    auto waiting = h.waitingInPriorityOrder();
    CHECK(waiting.size() == 5);   // stale entries never show up twice
    CHECK(waiting.size() >= 2 && waiting[0]->name() == "A" && waiting[1]->name() == "B");

    h.advance(1);   // tick 4: slow decliner's first hour
    const Patient* slow = nullptr;
    const Patient* steady = nullptr;
    const Patient* stableLimit = nullptr;
    for (const auto& p : h.patients()) {
        if (p->name() == "SlowOne") slow = p.get();
        if (p->name() == "Steady") steady = p.get();
        if (p->name() == "StableLimit") stableLimit = p.get();
    }
    CHECK(stableLimit && stableLimit->condition() == 1);   // stable: no gradual decline
    CHECK(slow && slow->condition() == 4);
    h.advance(4);
    CHECK(slow && slow->condition() == 5);
    CHECK(a.condition() == Patient::kCritical && a.wentCritical());   // capped at 10
    h.advance(20);
    CHECK(steady && steady->condition() == 2 && !steady->wentCritical());
    CHECK(steady && steady->ticksUntilCritical(h.tick()) > 0);
    // The Project 3 rule applies to everyone: past the 6-tick limit -> level 10.
    CHECK(stableLimit && stableLimit->condition() == Patient::kCritical && stableLimit->wentCritical());
    CHECK(stableLimit && stableLimit->timesWorsened() == 0);
    CHECK(a.timesWorsened() == 6);
    CHECK(h.stats().deteriorations >= 8);
}

// ===========================================================================
// Addition 3: shift scheduling
// ===========================================================================

void testShiftsRespected() {
    // The only doctor works 08:00-09:00; a patient arriving at 06:00 must wait.
    std::vector<std::unique_ptr<Doctor>> doctors;
    doctors.push_back(doc("Late", 8, 8, 9));
    std::vector<std::unique_ptr<Patient>> patients;
    patients.push_back(pat("Early", 2, simtime::toTick(1, 6 * 60), 1000, DeclineRate::Stable));
    Hospital h(std::move(doctors), std::move(patients), simtime::toTick(1, 6 * 60));
    CHECK(h.doctorTree().empty());   // nobody on duty yet
    h.advance(7);   // 07:45
    CHECK(h.stats().waiting == 1);
    h.advance(1);   // 08:00
    CHECK(h.stats().inTreatment == 1);
    CHECK(h.doctorTree().size() == 1);
}

// The proposal's example: Dr. Patel (high skill) and Dr. Kim (lower skill)
// are both free. Patel takes the level 9 patient, Kim the level 3 one.
void testSkillMatching() {
    std::vector<std::unique_ptr<Doctor>> doctors;
    doctors.push_back(doc("Kim", 4, 0, 0));
    doctors.push_back(doc("Patel", 9, 0, 0));
    doctors.push_back(doc("OffShift", 10, 8, 9));
    std::vector<std::unique_ptr<Patient>> patients;
    patients.push_back(pat("Mild", 3, 0, 100));
    patients.push_back(pat("Severe", 9, 0, 100));
    Hospital h(std::move(doctors), std::move(patients), 0);

    const Doctor* patel = findDoctor(h, "Patel");
    const Doctor* kim = findDoctor(h, "Kim");
    CHECK(patel && patel->currentPatient() && patel->currentPatient()->name() == "Severe");
    CHECK(kim && kim->currentPatient() && kim->currentPatient()->name() == "Mild");
    CHECK(findDoctor(h, "OffShift")->currentPatient() == nullptr);   // not on duty
    CHECK(h.availableDoctorsInPriorityOrder().empty());
}

void testAvailablePoolOrder() {
    std::vector<std::unique_ptr<Doctor>> doctors;
    doctors.push_back(doc("Junior", 2, 0, 0));
    doctors.push_back(doc("Expert", 10, 0, 0));
    doctors.push_back(doc("Late", 9, 8, 9));
    std::vector<std::unique_ptr<Patient>> patients;
    Hospital h(std::move(doctors), std::move(patients), simtime::toTick(1, 6 * 60));

    auto available = h.availableDoctorsInPriorityOrder();
    CHECK(available.size() == 2);
    CHECK(available.size() == 2 && available[0]->name() == "Expert" && available[1]->name() == "Junior");

    h.advance(8);   // 08:00: Late's shift starts
    available = h.availableDoctorsInPriorityOrder();
    CHECK(available.size() == 3);
    CHECK(available.size() == 3 && available[1]->name() == "Late");
    CHECK(h.doctorTree().size() == 3);

    h.advance(4);   // 09:00: Late's shift ends -> deleted from the doctor B-Tree
    available = h.availableDoctorsInPriorityOrder();
    CHECK(available.size() == 2);
    CHECK(h.doctorTree().size() == 2);
    CHECK(h.lookup("Late").doctors.empty());
    CHECK(h.doctorTree().validate());
}

// A doctor's shift ends mid-treatment: the patient goes back into triage and
// the next doctor on duty takes them.
void testHandoffAtShiftEnd() {
    std::vector<std::unique_ptr<Doctor>> doctors;
    doctors.push_back(doc("Night", 2, 0, 1));   // 00:00-01:00, slow worker
    doctors.push_back(doc("Day", 8, 1, 9));     // starts when Night leaves
    std::vector<std::unique_ptr<Patient>> patients;
    patients.push_back(pat("Hurt", 9, 0, 100, DeclineRate::Stable));
    Hospital h(std::move(doctors), std::move(patients), 0);

    const Doctor* night = findDoctor(h, "Night");
    const Doctor* day = findDoctor(h, "Day");
    const Patient& hurt = *h.patients()[0];
    CHECK(night->currentPatient() == &hurt);
    CHECK(night->treatmentTicksFor(hurt) > 4);   // would not finish before 01:00

    h.advance(simtime::kTicksPerHour);   // 01:00
    CHECK(!night->onDuty() && !night->isBusy());
    CHECK(day->onDuty() && day->currentPatient() == &hurt);   // matched again right away
    CHECK(hurt.handoffs() == 1 && h.stats().handoffs == 1);
    // Night worked 4 of their 9 ticks (treatment runs before shift changes in
    // a tick), so 4/9 of the treatment is kept.
    CHECK(std::abs(hurt.treatmentProgress() - 4.0 / 9.0) < 1e-9);
    // Day (skill 8) would need 1 + 3 = 4 ticks from scratch; with 4/9 done it
    // is 1 catch-up tick + ceil(3 * 5/9) = 2 ticks of the rest.
    CHECK(day->ticksRemaining() == 3);
    CHECK(h.lookup("Night, 40, 1986-01-01").message.find("off duty") != std::string::npos);
    CHECK(!h.doctorTree().contains(night->key()));
    CHECK(h.doctorTree().contains(day->key()));

    h.advance(20);
    CHECK(h.finished());
    const VisitStack* s = h.history().find(hurt.key());
    CHECK(s && s->peek().doctor == "Day");   // the doctor who finished gets the visit
}

// Over three days of random-ish shifts: the start queue is always in time
// order, "on duty" always agrees with the clock, and the doctor B-Tree
// always holds exactly the doctors on duty.
void testShiftScheduleConsistency() {
    std::vector<std::unique_ptr<Doctor>> doctors;
    const int starts[] = {22, 6, 14, 8, 0, 18, 10, 16};
    const int lengths[] = {8, 8, 8, 12, 8, 12, 8, 8};
    for (int i = 0; i < 8; ++i) {
        doctors.push_back(std::unique_ptr<Doctor>(new Doctor("Doc" + std::to_string(i), 40, "1986-01-01", 1 + i,
                                                             starts[i] * 60, ((starts[i] + lengths[i]) % 24) * 60)));
    }
    std::vector<std::unique_ptr<Patient>> patients;
    for (int i = 0; i < 60; ++i) patients.push_back(pat("P" + std::to_string(i), (i * 7) % 10, i * 4 + 30, 12));
    Hospital h(std::move(doctors), std::move(patients), simtime::toTick(1, 7 * 60));

    bool ordered = true, clockAgrees = true, treeAgrees = true, valid = true, treatingOnDuty = true;
    for (int t = 0; t < 3 * simtime::kTicksPerDay; ++t) {
        h.step();
        auto q = h.scheduler().upcomingStarts();
        for (std::size_t i = 1; i < q.size(); ++i)
            if (q[i - 1].tick > q[i].tick) ordered = false;
        if (!q.empty() && (q.front().tick <= h.tick() || q.back().tick > h.tick() + simtime::kTicksPerDay))
            ordered = false;
        std::size_t onDuty = 0;
        for (const auto& d : h.doctors()) {
            if (d->onDuty() != d->isOnShift(simtime::minuteOfDay(h.tick()))) clockAgrees = false;
            if (d->onDuty() != h.doctorTree().contains(d->key())) treeAgrees = false;
            if (d->isBusy() && !d->onDuty()) treatingOnDuty = false;
            onDuty += d->onDuty() ? 1 : 0;
        }
        if (onDuty != h.doctorTree().size()) treeAgrees = false;
        if (!h.doctorTree().validate() || !h.patientTree().validate()) valid = false;
    }
    CHECK(ordered);
    CHECK(clockAgrees);
    CHECK(treeAgrees);
    CHECK(valid);
    CHECK(treatingOnDuty);
    CHECK(h.doctorTree().deleteStats().deletes > 10);   // doctors were deleted at shift ends
    CHECK(h.finished());
}

// ===========================================================================
// The real dataset, end to end
// ===========================================================================

void testDataLoader() {
    auto patients = dataloader::loadPatients("data/patients.csv");
    bool hasEach[3] = {false, false, false};
    for (const auto& p : patients) hasEach[static_cast<int>(p->declineRate())] = true;
    CHECK(hasEach[0] && hasEach[1] && hasEach[2]);
    auto history = dataloader::loadHistory("data/history.csv");
    CHECK(history.size() >= 10);
    CHECK(dataloader::defaultDeclineRate(45) == DeclineRate::Fast);
    CHECK(dataloader::defaultDeclineRate(120) == DeclineRate::Slow);
    CHECK(dataloader::defaultDeclineRate(300) == DeclineRate::Stable);
    CHECK(parseDeclineRate(" FAST ") == DeclineRate::Fast);
}

void testDatasetRun() {
    auto h = Hospital::fromFiles("data/doctors.csv", "data/patients.csv", "data/history.csv");
    const std::size_t visits = h->patients().size();
    CHECK(visits >= 60);
    std::set<PersonKey> people;
    for (const auto& p : h->patients()) people.insert(p->key());
    for (const auto& r : dataloader::loadHistory("data/history.csv")) people.insert(r.key);
    CHECK(people.size() < visits + dataloader::loadHistory("data/history.csv").size());   // some repeat

    bool ordered = true, doctorsLegal = true, treesValid = true, activeMatches = true;
    for (int i = 0; i < 4 * simtime::kTicksPerDay && !h->finished(); ++i) {
        h->step();
        // The waiting list must never put a lower level before a higher one.
        auto w = h->waitingInPriorityOrder();
        for (std::size_t j = 1; j < w.size(); ++j)
            if (w[j - 1]->condition() < w[j]->condition()) ordered = false;
        // Only on-duty doctors treat patients.
        for (const auto& d : h->doctors())
            if (d->isBusy() && !d->onDuty()) doctorsLegal = false;
        // The patient B-Tree holds exactly the patients in the hospital.
        std::size_t active = 0;
        for (const auto& p : h->patients())
            if (p->status() == PatientStatus::Waiting || p->status() == PatientStatus::InTreatment) ++active;
        if (active != h->patientTree().size()) activeMatches = false;
        if (!h->patientTree().validate() || !h->doctorTree().validate()) treesValid = false;
    }
    CHECK(ordered);
    CHECK(doctorsLegal);
    CHECK(treesValid);
    CHECK(activeMatches);
    CHECK(h->finished());
    CHECK(h->patientTree().empty());                       // everyone was deleted on discharge
    CHECK(h->patientTree().deleteStats().deletes == visits);
    CHECK(h->history().size() == people.size());           // one stack per person
    HospitalStats s = h->stats();
    CHECK(s.historyVisits == visits + dataloader::loadHistory("data/history.csv").size());
    CHECK(s.deteriorations > 0 && s.returningPatients > 0 && s.followUps > 0);

    // Lookups: two different "Sam Lee, 34" plus "Sam Lee, 52" all have history.
    LookupResult sams = h->lookup("sam lee");
    CHECK(sams.patients.empty() && sams.histories.size() == 3);
    LookupResult exact = h->lookup("Sam Lee, 34, 1991-12-30");
    CHECK(exact.exact && exact.histories.size() == 1);
    CHECK(exact.histories.size() == 1 && exact.histories[0].visits->peek().diagnosis == "Allergic rash");
    // Returned on Day 2: two visits, the cast check on top.
    LookupResult wrist = h->lookup("Sam Lee, 34, 1992-02-14");
    CHECK(wrist.histories.size() == 1 && wrist.histories[0].visits->size() == 2);
    CHECK(wrist.histories.size() == 1 && wrist.histories[0].visits->peek().diagnosis == "Broken wrist - cast check");
    // Never came in during the simulation, only imported history.
    LookupResult arthur = h->lookup("Arthur Bell, 74, 1952-05-03");
    CHECK(arthur.histories.size() == 1 && arthur.histories[0].visits->size() == 2);
    LookupResult missing = h->lookup("Sam Lee, 34, 2000-01-01");
    CHECK(missing.patients.empty() && missing.histories.empty());
}

}  // namespace

int main() {
    // Project 3: insert and search
    testBTreeBasics();
    testBTreeRandom<2>(2000, 1);
    testBTreeRandom<3>(2000, 2);
    testBTreeRandom<5>(2000, 3);
    testBTreeRandom<3>(7, 4);
    testPersonKey();
    testDoctorShifts();
    // Addition 1: delete
    testBTreeDeleteBasics();
    testBTreeDeleteRandom<2>(20000, 11);
    testBTreeDeleteRandom<3>(20000, 12);
    testBTreeDeleteRandom<5>(20000, 13);
    // Addition 4: history
    testHashTable();
    testPersonKeyHash();
    testStack();
    testDates();
    testTreatmentText();
    // Addition 2: triage and deterioration
    testTriageAndCritical();
    testDeterioration();
    // Addition 3: shifts
    testShiftsRespected();
    testSkillMatching();
    testAvailablePoolOrder();
    testHandoffAtShiftEnd();
    testShiftScheduleConsistency();
    // Everything together
    try {
        testDischargeMovesToHistory();
        testReturningPatient();
        testReturningAfterBirthday();
        testFollowUpNote();
        testSamePersonHeldBack();
        testDataLoader();
        testDatasetRun();
    } catch (const std::exception& e) {
        ++failures;
        std::cerr << "FAILED: threw: " << e.what() << '\n';
    }

    std::cout << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
