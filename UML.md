# UML Class Diagram (Project 4)

GitHub renders the diagram below automatically. (`+` public, `-` private; static members are underlined.)
A picture of the same diagram, for viewers that do not render Mermaid, is in [docs/UML.png](docs/UML.png) and [docs/UML.pdf](docs/UML.pdf).
The same diagram split into three readable parts (engine, data structures, people/GUI) is in
[docs/UML_part1.pdf](docs/UML_part1.pdf), [docs/UML_part2.pdf](docs/UML_part2.pdf) and [docs/UML_part3.pdf](docs/UML_part3.pdf), and in `Report.pdf`.
A one-page overview with class names and relationships only is in [docs/UML_overview.pdf](docs/UML_overview.pdf).

Classes and members that are new in Project 4 are marked **(P4)** in the notes under the diagram.

```mermaid
classDiagram
    direction LR

    class PersonKey {
        +int kUnknownAge = -1$
        -string name_
        -string folded_
        -int age_
        -string dob_
        +name() string
        +age() int
        +dob() string
        +folded() string
        +operator<(other) bool
        +operator==(other) bool
        +toString() string
        +prefixRange(prefix)$ pair#lt;PersonKey, PersonKey#gt;
    }

    class PersonKeyHash {
        +operator()(key) size_t
    }

    class Person {
        -PersonKey key_
        +key() PersonKey
        +name() string
        +age() int
        +dob() string
    }

    class Patient {
        +int kSlowDeclineTicks = 4$
        -int condition_
        -int initialCondition_
        -int worstCondition_
        -string ailment_
        -int criticalLimitTicks_
        -DeclineRate rate_
        -PatientStatus status_
        -bool returning_
        -int timesWorsened_
        -int handoffs_
        -double treatmentProgress_
        -int waitStartTick_
        -int waitedBefore_
        +declineRate() DeclineRate
        +treatmentProgress() double
        +ticksWaited(now) int
        +ticksUntilCritical(now) int
        +declinesAt(now) bool
        +admit(tick)
        +worsen() bool
        +becomeCritical()
        +startTreatment(doctor, tick)
        +returnToQueue(tick, fractionDone)
        +discharge(tick)
    }

    class DeclineRate {
        <<enumeration>>
        Stable
        Slow
        Fast
    }

    class PatientStatus {
        <<enumeration>>
        NotArrived
        Waiting
        InTreatment
        Discharged
    }

    class Doctor {
        -int skill_
        -int shiftStart_
        -int shiftEnd_
        -bool onDuty_
        -Patient* patient_
        -int ticksRemaining_
        -int ticksTotal_
        -double startProgress_
        -int handoffs_
        +skill() int
        +isOnShift(minuteOfDay) bool
        +worksAllDay() bool
        +onDuty() bool
        +setOnDuty(on)
        +treatmentTicksFor(patient) int
        +beginTreatment(patient, ticks)
        +advanceTreatment() Patient*
        +stopTreatment() Patient*
        +fractionDone() double
    }

    class BTree~Key, Value, T~ {
        -unique_ptr~Node~ root_
        -size_t size_
        -DeleteStats stats_
        +insert(key, value) bool
        +search(key, nodesVisited) Value*
        +remove(key) bool
        +rangeSearch(lo, hi, fn)
        +forEach(fn)
        +forEachNodeByLevel(fn)
        +deleteStats() DeleteStats
        +height() int
        +validate(why) bool
        -removeFrom(x, key)
        -merge(x, i)
        -borrowFromLeft(x, i)
        -borrowFromRight(x, i)
        -splitChild(x, i)$
        -insertNonFull(node, entry)$
    }

    class Node {
        +bool leaf
        +vector~Entry~ entries
        +vector~unique_ptr~Node~~ children
    }

    class DeleteStats {
        +size_t deletes
        +size_t fromLeaf
        +size_t fromInternal
        +size_t borrows
        +size_t merges
        +size_t rootShrinks
    }

    class HashTable~Key, Value, Hash~ {
        +double kMaxLoadFactor = 0.75$
        -vector~vector~Slot~~ buckets_
        -size_t size_
        +find(key, compared) Value*
        +insert(key, value) bool
        +getOrInsert(key) Value&
        +storedKey(key) Key*
        +refreshKey(key) bool
        +erase(key) bool
        +forEach(fn)
        +loadFactor() double
        +longestChain() size_t
        -rehash(newCount)
    }

    class Stack~T~ {
        -vector~T~ items_
        +push(item)
        +pop()
        +peek() T
        +fromTop(i) T
        +size() size_t
    }

    class Visit {
        +string date
        +string time
        +string diagnosis
        +string treatment
        +string doctor
        +int arrivalLevel
        +int worstLevel
        +string followUpOf
    }

    class HistoryRecord {
        +PersonKey key
        +Visit visit
    }

    class ShiftScheduler {
        -queue~ShiftEvent~ starts_
        -priority_queue~ShiftEvent~ ends_
        +begin(doctors, startTick) vector~Doctor*~
        +shiftsEndingBy(tick) vector~Doctor*~
        +shiftsStartingBy(tick) vector~Doctor*~
        +upcomingStarts() vector~ShiftEvent~
        +upcomingEnds() vector~ShiftEvent~
        +nextStartFor(doctor) int
        +shiftLengthTicks(doctor)$ int
    }

    class ShiftEvent {
        +int tick
        +Doctor* doctor
    }

    class TriageEntry {
        +int condition
        +int arrivalTick
        +long long order
        +Patient* patient
    }

    class TriageOrder {
        +operator()(a, b) bool
    }

    class AvailableDoctorOrder {
        +operator()(a, b) bool
    }

    class Hospital {
        +int kBTreeDegree = 3$
        -vector~unique_ptr~Doctor~~ doctors_
        -vector~unique_ptr~Patient~~ patients_
        -vector~Patient*~ heldBack_
        -BTree#lt;PersonKey, Patient*, 3#gt; patientTree_
        -BTree#lt;PersonKey, Doctor*, 3#gt; doctorTree_
        -priority_queue~TriageEntry~ triage_
        -priority_queue~Doctor*~ available_
        -ShiftScheduler scheduler_
        -HashTable#lt;PersonKey, Stack#lt;Visit#gt;#gt; history_
        -BTree#lt;PersonKey, bool, 3#gt; historyIndex_
        -deque~string~ log_
        -int tick_
        +fromFiles(doctors, patients, history)$ unique_ptr~Hospital~
        +step()
        +advance(ticks)
        +finished() bool
        +waitingInPriorityOrder() vector~Patient*~
        +availableDoctorsInPriorityOrder() vector~Doctor*~
        +stats() HospitalStats
        +lookup(query) LookupResult
        +addFollowUp(key, note, message) bool
        -finishTreatments()
        -changeShifts()
        -admitArrivals()
        -updateWaitingPatients()
        -assignDoctors()
        -goOnDuty(doctor)
        -goOffDuty(doctor)
        -recordVisit(patient, doctor)
        -popNextPatient() Patient*
        -topAvailableDoctor() Doctor*
    }

    class HospitalStats {
        +int waiting
        +int inTreatment
        +int discharged
        +int wentCritical
        +int doctorsOnDuty
        +double averageWaitTicks
        +int deteriorations
        +int handoffs
        +int returningPatients
        +int followUps
        +size_t historyPatients
        +size_t historyVisits
    }

    class LookupResult {
        +bool exact
        +string message
        +vector~Patient*~ patients
        +vector~Doctor*~ doctors
        +vector~HistoryMatch~ histories
        +int patientNodesVisited
        +int historyKeysCompared
    }

    class HistoryMatch {
        +PersonKey key
        +Stack~Visit~* visits
    }

    class HospitalGui {
        -Hospital& hospital_
        -float scale_
        -sf::RenderWindow window_
        -sf::View canvas_
        -Tab tab_
        -LookupResult lookup_
        +run() int
        -setScale(scale)
        -toCanvas(px, py) Vector2f
        -drawWaiting()
        -drawDoctors()
        -drawLog()
        -drawLookup(area)
        -drawHistoryCard(match, x, y, w)
        -drawTreeView(area)
        -drawShifts(area)
        -clickRow(x, y)
        -beginClip(box)
        -endClip()
    }

    class dataloader {
        <<namespace>>
        +loadDoctors(path)$ vector~unique_ptr~Doctor~~
        +loadPatients(path)$ vector~unique_ptr~Patient~~
        +loadHistory(path)$ vector~HistoryRecord~
        +defaultDeclineRate(limit)$ DeclineRate
    }

    class simtime {
        <<namespace>>
        +int kMinutesPerTick = 15$
        +formatClock(tick)$ string
        +formatDate(tick)$ string
        +parseDate(text)$ int
    }

    Person *-- PersonKey
    Person <|-- Patient
    Person <|-- Doctor
    Patient --> PatientStatus
    Patient --> DeclineRate
    Patient --> Doctor : treated by
    Doctor --> Patient : treating
    BTree *-- Node
    BTree *-- DeleteStats
    HashTable ..> PersonKeyHash : hashes with
    HashTable *-- "many" Stack : one per patient
    Stack *-- "many" Visit
    HistoryRecord *-- Visit
    ShiftScheduler *-- "many" ShiftEvent
    ShiftEvent --> Doctor
    Hospital *-- "many" Patient : owns
    Hospital *-- "many" Doctor : owns
    Hospital *-- "3" BTree : patientTree_, doctorTree_, historyIndex_
    Hospital *-- HashTable : history_
    Hospital *-- ShiftScheduler : scheduler_
    Hospital *-- TriageEntry : triage_
    TriageOrder ..> TriageEntry : compares
    AvailableDoctorOrder ..> Doctor : compares skill
    Hospital ..> HospitalStats : creates
    Hospital ..> LookupResult : creates
    LookupResult *-- HistoryMatch
    Hospital ..> dataloader : uses
    Hospital ..> simtime : uses
    dataloader ..> HistoryRecord : creates
    HospitalGui --> Hospital : displays / drives
```

**New in Project 4:** `BTree::remove` and its helpers (`removeFrom`, `merge`, `borrowFromLeft`,
`borrowFromRight`) and `DeleteStats`; `HashTable`, `Stack`, `Visit`, `HistoryRecord`,
`HistoryMatch`, `PersonKeyHash`; `ShiftScheduler` and `ShiftEvent`; `DeclineRate` and the
deterioration and handoff-progress members of `Patient`; `onDuty`, `stopTreatment` and
`fractionDone` in `Doctor`; the persistent `available_` pool, `history_`, `historyIndex_` and
`scheduler_` in `Hospital`; the history cards, Shifts tab and click-to-look-up in `HospitalGui`.

**Changed after grading feedback:** `PersonKey` identity is now name + date of birth (the age is
kept for display only and is not part of `==`, `<` or the hash, so a patient who comes back
after a birthday still finds their history); `kUnknownAge` for lookups typed without an age;
`HashTable::storedKey` and `refreshKey` so the stored copy of a key can pick up the new age;
`scale_`, `canvas_`, `setScale` and `toCanvas` in `HospitalGui` for the zoomable window.
