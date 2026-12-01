# Nota Hospital ER Simulation (CS 201 Project 4)

A C++17 / SFML simulation of the Nota Hospital emergency room. Patients arrive with a
condition level from 0 (healthy) to 10 (critical), wait in a triage priority queue, get worse
while they wait, and are treated by doctors who work scheduled shifts. People in the hospital
are kept in B-Trees we wrote ourselves, and every patient's visit history is kept in a hash
table of stacks.

Project 4 builds on our Project 3 simulation and adds four parts, as in our proposal:

1. **B-Tree delete**, so the B-Trees hold only the people who are in the hospital right now.
2. **ER triage with patient deterioration** (fast, slow and stable decliners).
3. **Shift scheduling** with a queue of shift starts, a heap of shift ends and a priority queue of available doctors.
4. **Patient history records**: a hash table of per-patient stacks, with a lookup panel.

**Team:** Sameeksha Sharma, Sydney Renninger, Long Huynh, Anh Thu Nguyen

- **Report as a PDF, with the UML class diagram: [Report.pdf](Report.pdf)**
- UML class diagram: [UML.md](UML.md) (renders on GitHub), and a picture of it: [docs/UML.png](docs/UML.png), [docs/UML.pdf](docs/UML.pdf)
- Data: [data/doctors.csv](data/doctors.csv), [data/patients.csv](data/patients.csv), [data/history.csv](data/history.csv)
- Our Project 3 report (including why we chose t = 3): [docs/Project3_Report.pdf](docs/Project3_Report.pdf)

---

## Building and running

You need a C++17 compiler and `make`. Only the GUI needs **SFML** (2.5+ or 3.x).

| Command | What it does |
| --- | --- |
| `make` | builds the SFML GUI (`./hospital`) |
| `make run` | builds and runs the GUI |
| `make cli` | builds the console version (`./hospital_cli`), no SFML needed |
| `make test` | builds and runs the test suite (`./hospital_tests`) |
| `make data` | generates the larger synthetic dataset (`data/*_large.csv`) |
| `make run-large` | generates that dataset if needed and runs the GUI on it |
| `make clean` | removes all build output |

Run the programs from the project folder so they can find `data/`. With no arguments they
load `data/doctors.csv`, `data/patients.csv` and `data/history.csv`. Other files can be given
as `./hospital doctors.csv patients.csv [history.csv]` (the same for `./hospital_cli`). The GUI
opens zoomed to fit your screen; `./hospital --scale 1.5` picks a zoom, and `+` / `-` / `0`
change it while it runs.

Installing SFML:

- **Ubuntu/WSL:** `sudo apt install libsfml-dev`, then `make`
- **macOS:** `brew install sfml`, then `make` (the Makefile finds Homebrew automatically)
- **Windows (MSYS2):** `pacman -S mingw-w64-ucrt-x86_64-sfml`, then `make`
- **Somewhere else:** `make SFML_DIR=/path/to/SFML` (the folder that contains `include/` and `lib/`).
  On Windows the SFML `bin/*.dll` files must be on your `PATH` or next to `hospital.exe`.

The GUI uses a system font (Segoe UI/Arial on Windows, Arial/Helvetica on macOS,
DejaVu/Liberation/Noto on Linux). If none is found, copy any `.ttf` file to `assets/font.ttf`.

---

## 1. How does the new simulation work?

### Time

Time still moves only when the user presses a button. One press is one **tick**, which is 15
minutes of hospital time. The simulation starts on Day 1 (Monday 2026-11-16) at 06:00.

The four additions work together as one flow, the same one we described in the proposal:

> Patient arrives → inserted into the active patient B-Tree and the triage priority queue →
> gets worse while waiting → matched with the best free doctor on shift → treated → deleted from
> the active B-Tree → visit pushed onto the patient's stack in the history hash table.
> Patient returns → hash lookup finds the old stack → the doctor sees the latest visit first.

Each tick, `Hospital::step()` does these steps in order:

1. **Treatments progress.** When a treatment finishes, the patient is discharged, **deleted
   from the patient B-Tree** (Addition 1), and the visit is **pushed onto their history stack**
   (Addition 4). The doctor goes back into the pool of available doctors.
2. **Shift changes** (Addition 3). Doctors whose shift ends are **deleted from the doctor
   B-Tree**; if one was treating someone, that patient goes back into triage. Doctors whose
   shift starts are inserted into the doctor B-Tree and the available pool.
3. **Arrivals.** New patients are inserted into the patient B-Tree and pushed onto the triage
   queue. A **hash lookup** tells us if they have been here before (Addition 4).
4. **Deterioration** (Addition 2). Every waiting patient may get one level worse, at their own
   rate. A fast or slow decliner who passes their time limit becomes critical (level 10).
5. **Matching** (Addition 3). The highest-skill free doctor takes the most urgent patient,
   the next doctor takes the next patient, and so on. When a doctor takes a returning patient,
   they open the chart: a **peek** at the top of the history stack.

### Considerations from the assignment

Everything Project 3 required still holds, now with the Project 4 additions on top:

| Requirement | How we handle it |
| --- | --- |
| Doctors have different skill levels and take different amounts of time | Skill 1-10. Treatment time = `1 + ceil(condition * (12 - skill) / 12)` ticks, so sicker patients take longer and better doctors work faster (level 10: 45 min with skill 10, 2 h 15 m with skill 3). After a handoff only the unfinished part is counted. |
| Doctors have set shifts and are not always working | The `ShiftScheduler` (Addition 3) puts doctors on and off duty from their shift times, including overnight shifts such as 22:00-06:00. Only on-duty doctors are in the doctor B-Tree and the available pool, so off-duty doctors never take patients. |
| Patients may enter a critical state if not cared for within a time limit | Every patient has a time limit (`time_limit_min`); anyone still waiting past it becomes level 10. On top of that, fast and slow decliners get worse gradually while they wait (Addition 2). |
| Patients enter and leave with a condition level; some arrive at the same time | Arrival day/time and condition come from `patients.csv`. Group arrivals are logged (a car accident brings 4 patients at 08:30). Patients leave when discharged and are deleted from the patient B-Tree (Addition 1); some come back later (Addition 4). |
| Condition 10 is critical, 0 is healthy | Levels are 0-10 everywhere; level 10 is shown in red and sorts first; a discharged patient is level 0. |
| Time moves slowly, at the press of a button | One press = one tick = 15 minutes (Space, +1 hour, or Auto). |
| We know a patient's condition before they are seen | Patients are ordered by condition in the triage queue as soon as they arrive. |
| Use a B-Tree for patient and doctor data (insert and search) | Our own `BTree` (t = 3) holds active patients and on-duty doctors, with insert, search, range search and, for Project 4, **delete**. |
| A data structure to decide who is seen next | `std::priority_queue` (binary heap) for triage, with stale-entry skipping when a patient gets worse; a second one for the available doctors. Library containers are allowed. |
| Our own dataset (cite it if from the internet) | `data/*.csv` were written by the team and are fictional; `tools/generate_data.cpp` makes a larger one. No outside data was used. |
| Visual component with SFML | The SFML window described below (waiting room, doctors, log, and Lookup / B-Trees / Shifts tabs). |
| Makefile, UML class diagram, report | `Makefile` (`make`, `make test`, `make cli`, ...), `UML.md` + `docs/UML*.pdf`, and this report (`README.md` / `Report.pdf`). |
| Project 4: 3-4 substantial additions (team of four) | Four additions, as in our proposal: B-Tree delete, triage with deterioration, shift scheduling, patient history (hash table + stacks). |
| Project 4: B-Tree delete, with why it is needed | Addition 1 below. |
| Project 4: additional data structures, with why they are needed | Hash table, stacks, a shift queue, a shift-end heap, and a history index, each explained below. |
| Project 4: additional visual components | History cards in Lookup, the Shifts tab, delete counts in the B-Trees tab, click-to-look-up, and decline tags in the waiting room. |

### Addition 1: B-Tree delete

**What it does.** `BTree::remove(key)` (in `include/BTree.h`) deletes a key using the
one-pass, top-down algorithm from CLRS chapter 18. Before the search steps into a child, it
makes sure the child has at least `t` keys, so deleting from it can never leave a node with
fewer than `t - 1`. It handles every case:

| Case | Situation | What `remove` does |
| --- | --- | --- |
| 1 | key is in a leaf | erase it from the leaf |
| 2a | key is in an inside node, the child before it has at least `t` keys | replace the key with its predecessor, then delete the predecessor from that child |
| 2b | same, the child after it has at least `t` keys | replace it with its successor, then delete the successor |
| 2c | both children have only `t - 1` keys | **merge** the two children around the key, then delete from the merged node |
| 3a | the child we need to step into has `t - 1` keys, but a sibling has more | **borrow** a key from the left or right sibling, rotating it through the parent |
| 3b | the child and its siblings all have `t - 1` keys | **merge** the child with a sibling, pulling the separator key down |
| root | a merge leaves the root with no keys | its only child becomes the new root, and the tree **shrinks** by one level |

The tree keeps running counts of deletes, borrows, merges and root shrinks (`DeleteStats`),
which the GUI shows in the B-Trees tab.

**Why we need it.** In Project 4 the B-Trees hold only the people who are in the hospital
right now: patients who are waiting or being treated, and doctors who are on duty. When a
patient is discharged we delete them from the patient B-Tree, and when a doctor's shift ends
we delete them from the doctor B-Tree. Without delete, the trees would fill up with people who
have left, searches would get slower over a multi-day run, and the "who is in the hospital"
lookup would be wrong. Nothing is lost when we delete a patient: their visit is already in the
history hash table (Addition 4).

**Example.** Sam Lee (34, born 1992-02-14) arrives at 06:00 with a broken wrist and is
discharged at 06:45. He is deleted from the patient B-Tree, so searching the tree for him
returns "not found", but the lookup panel still shows his visit from the history table
("Not in the hospital now; history found.").

By the time the last patient leaves our dataset (Day 2 13:45), the patient tree has inserted
and deleted all 67 visits (1 borrow, 2 merges, 2 root shrinks) and is empty again; the doctor
tree has 10 deletes, one per shift end. On the larger generated dataset the patient tree does
431 deletes with 63 borrows, 61 merges and 28 root shrinks.

**Testing.** `make test` runs 20,000 random inserts and deletes for t = 2, 3 and 5, compares
the tree with `std::map` after every operation, checks every B-Tree rule after every operation,
and checks that every case (leaf, inside node, borrow, merge, root shrink) actually happened.
The full-dataset test also checks after every tick that the patient B-Tree holds exactly the
patients who are waiting or in treatment and the doctor B-Tree holds exactly the doctors on duty.

### Addition 2: ER triage and patient deterioration

**What it does.** Waiting patients are kept in a priority queue (`std::priority_queue` of
`TriageEntry`, ordered by `TriageOrder`). The highest condition level is seen first, so level 10
patients are always treated before everyone else. If two patients have the same level, the one
who has waited longest (arrived first) goes first, as in our proposal.

Every patient now has a **decline rate** (the new `decline` column in `patients.csv`):

| Rate | While waiting | Example from our data |
| --- | --- | --- |
| **fast** | one level worse every tick (15 min): 6 → 7 → 8 → 9 → 10 | chest pain, stroke symptoms, asthma attack |
| **slow** | one level worse every hour of waiting | high fever, kidney stone, migraine |
| **stable** | does not get worse | broken wrist, sprained ankle, sore throat |

Every patient also keeps the Project 3 rule: anyone not seen within their time limit goes
straight to critical (level 10). For a stable patient that is the only way to become critical,
and stable patients have the longest limits, so in practice fast decliners become critical,
slow ones sometimes do, and stable ones almost never do, which is closer to a real ER. (If a file has no `decline` column, the rate is
worked out from the time limit: an hour or less is fast, up to three hours is slow, the rest stable.)

**The queue update problem.** A binary heap cannot change the priority of something already in
it, and it does not know a patient got worse. Each tick, the simulation walks the active patient
B-Tree, and for every waiting patient decides whether they get worse (`Patient::declinesAt`).
When a patient's level goes up, we **push a new entry** with the new level and leave the old
entry where it is. When we pop a patient to treat, we check the entry first: if the patient is
no longer waiting (already discharged or being treated), or the level saved in the entry does not
match their current level, the entry is out of date, so we skip it and pop again
(`Hospital::popNextPatient`). This lets us use the library priority queue, and we never have to
search inside the heap. Each push and pop is still O(log n); stale entries are removed the
first time they reach the top.

**Example (the one from our proposal, as a test).** Patient A arrives at level 4 and is a fast
decliner. After 3 ticks A is at level 7. Patient B arrives at level 5. A is now seen before B.

**Example (from the dataset).** Robert Chen arrives at 06:15 at level 8 with chest pain, a fast
decliner. Both doctors are busy. At 06:30 he is level 9, and at 06:45 he is critical (level 10)
and turns red in the waiting room. Dr. Maya Patel frees up at 06:45 and takes him first.

Over Day 1 and Day 2, patients get worse 22 times while waiting and 8 of the 67 reach level 10.

### Addition 3: Shift scheduling

**What it does.** `ShiftScheduler` (`include/ShiftScheduler.h`) decides who works at each tick.

- **A queue of shift starts** (`std::queue<ShiftEvent>`), in the order the shifts start. When a
  shift starts, the doctor is popped off the front, put on duty, inserted into the doctor B-Tree
  and the available pool, and their start time for **the next day is pushed onto the back**.
  Every start in the queue is within the next 24 hours and the new one is exactly 24 hours after
  the one just popped, so it is later than everything already in the queue. The queue therefore
  stays in time order forever without ever being sorted again (we only sort once, at startup).
- **A min-heap of shift ends** (`std::priority_queue` ordered by end time). When a shift
  starts, its end time goes into the heap, and each tick we pop every shift that has ended. The
  doctor goes off duty and is deleted from the doctor B-Tree.
- **A priority queue of available doctors ordered by skill** (`AvailableDoctorOrder`). The most
  critical waiting patient is matched with the highest-skill doctor who is free. It is kept
  between ticks: doctors are pushed when their shift starts and when they finish a patient, and
  it uses the same "skip stale entries" idea as triage (a doctor who went off duty or became
  busy is skipped when they reach the top).
- **Handoffs.** If a doctor's shift ends while they are treating someone, the patient goes back
  into the triage queue (at their current level) and is matched with another doctor. The
  patient keeps the part of the treatment that was already done (`Patient::treatmentProgress`):
  the new doctor spends one tick catching up on the case and then does only the rest, at their
  own speed.

Doctors with a 24-hour shift (start time equal to end time) are simply on duty the whole time.

**Why we need it.** In Project 3, shifts were just data the program checked. Now they change who
can treat patients, the doctor B-Tree only holds doctors who are actually in the building, and a
shift change can interrupt a treatment, which is how a real hospital behaves.

**Example (from our proposal, as a test).** Dr. Patel (skill 9) and Dr. Kim (skill 4) are both
free. A level 9 patient and a level 3 patient are waiting. Dr. Patel takes the level 9 patient
and Dr. Kim takes the level 3 patient.

**Example (from the dataset).** At 07:15 Dr. Sofia Alvarez (00:00-08:00) starts treating Tom
Walsh's kidney stone, about an hour of care. At 08:00 her shift ends with the treatment 75%
done: she is deleted from the doctor B-Tree, Tom goes back into triage, and Dr. Daniel Kim,
whose shift starts the same tick, takes him. Because most of the work is done, Dr. Kim needs
only 30 minutes instead of 1 h 15 m. There are 3 handoffs like this over the first two days.

### Addition 4: Patient history records (hash table + stack)

**What it does.** Every visit is saved as a `Visit`: date, time, diagnosis (the ailment),
treatment, doctor, the level on arrival and the worst level reached while waiting.

- **A stack per patient** (`Stack<Visit>` in `include/Stack.h`). A new visit is pushed on top,
  so the top is always the most recent visit. When a doctor opens a patient's chart we **peek**
  at the top, so the doctor sees where the patient left off.
- **A hash table of all patients** (`HashTable<PersonKey, Stack<Visit>, PersonKeyHash>` in
  `include/HashTable.h`, written by us). The key is **name + date of birth** (see "Choosing the
  key" below). The table uses separate chaining: each bucket is a small vector of key/value
  slots, and when the load factor would pass 0.75 the bucket array doubles and every entry is
  rehashed. The hash function (`PersonKeyHash`) is 64-bit FNV-1a over the lower-case name and
  the date of birth, the same fields that `PersonKey::operator==` compares, so "sam lee" and
  "Sam Lee" find the same history. A lookup is O(1) on average: hash the key, then compare only
  the keys in one short chain (on our data the longest chain is 4 keys on the small dataset, at
  load factor 0.47, and 3 on the generated one).
- **Follow-ups.** When a patient comes back within 30 days, the new visit is pushed on top and
  marked as a follow-up to the date of the previous one. A doctor can also add a follow-up note
  (`Hospital::addFollowUp`, the `u` command in the console version), which pushes a new entry
  with the new treatment. Old entries are never edited, so no history is lost.
- **History from before the simulation** is loaded from `data/history.csv` and pushed onto
  the stacks, oldest first, before Day 1 starts.
- **A sorted index for name searches.** A hash table has no order, so it cannot answer "every
  patient whose name starts with Sam" without looking at every key. We also keep every history
  key in a small B-Tree (`historyIndex_`, our same B-Tree class). A name-prefix lookup
  range-searches that index (O(log n + k)) and then does one O(1) hash lookup per match.

**Choosing the key.** Our proposal keyed the history by name + age + date of birth, and our
first build did that. It has a real flaw: **age changes every year**. A patient recorded at
33 who comes back at 34 would get a different key, so the hash lookup would miss all of their
earlier visits, and they would end up with two separate histories. Age also adds nothing to
uniqueness: the assignment guarantees the date of birth is unique for each name and age, and
two people born on the same day always have the same age, so name + date of birth is already
unique. (Real hospitals avoid the problem with a medical record number; our data has none.)

So `PersonKey` now compares, orders and hashes **only the name (case-insensitive) and the date
of birth**. The age is still stored and shown, but it is not part of the key. When a returning
patient's age has changed, `recordVisit` refreshes the stored copy of the key
(`HashTable::refreshKey`, which stays in the same bucket because equal keys hash the same), and
updates the sorted history index with one B-Tree delete and one insert, so the history card
shows the current age. In the lookup box an age is now optional: `Robert Chen, 1959-04-22` and
`Robert Chen, 67, 1959-04-22` find the same person, and so does a wrong or old age. A test
(`testReturningAfterBirthday`) loads a visit recorded at age 33, admits the same person at 34,
and checks that they are recognised as returning, that both visits are on one stack, and that
every form of lookup finds them with the new age.

**Why we use these structures.** History lookups are always exact ("find this patient"), never
"everyone between A and B", so we do not need the sorted order a B-Tree keeps, and a hash table
is faster for exact matches. A stack fits because the most recent visit matters most and the
older visits are kept underneath it. The B-Trees and the hash table have different jobs: the
B-Trees answer "who is in the hospital right now?" and support name-prefix range searches;
the hash table answers "what happened to this person before?", even long after they left.

**Example.** Robert Chen (67, born 1959-04-22) has two visits in `history.csv` (August and
October). When he arrives on Day 1 the hash lookup finds his stack and the log shows his last
visit. When Dr. Patel takes him, she peeks at the top: the October blood-pressure visit. After
treatment his chest-pain visit is pushed on top (3 visits). On Day 2 at 09:00 he comes back
with recurring chest pain; this time the top of the stack is yesterday's visit, so that is what
Dr. Kim sees first, and the new visit is recorded as a follow-up to 2026-11-16.

Over two days, 17 arrivals are returning patients, 11 visits are follow-ups, and the history
table ends with 60 patients and 80 visits.

### Data structures used

| Structure | Where | Why |
| --- | --- | --- |
| B-Tree, t = 3 (ours) | active patients, on-duty doctors | sorted, balanced; exact search and name-prefix range search; **insert and delete** as people come and go |
| Hash table with chaining (ours) | patient history | O(1) average exact lookup by name + date of birth |
| Stack | one per patient, inside the hash table | latest visit on top (peek), older visits kept underneath |
| B-Tree, t = 3 (ours) | sorted index of history keys | name-prefix search of the history in O(log n + k) |
| Priority queue (binary heap) | triage | most urgent patient first; lazy updates when a patient gets worse |
| Priority queue (binary heap) | available doctors | highest-skill free doctor first |
| FIFO queue | shift starts | next shift to start is always at the front; rotates daily |
| Min-heap | shift ends | next shift to end is always on top |
| `std::deque` | event log | capped at 500 lines |

### Complexity

n is the number of keys in a tree or table, t = 3 is the B-Tree minimum degree, P is the number
of patients in the hospital, W the number waiting, D the number of doctors on duty, and k the
number of matches a search returns.

| Operation | Cost | Why |
| ------------ | ---------- | ------------------------------ |
| B-Tree search | $O(t \log_t n)$ | the tree has height at most $\log_t((n+1)/2)$; each node is scanned in O(t) |
| B-Tree insert | $O(t \log_t n)$ | one pass down; each split moves O(t) keys |
| **B-Tree delete** | **$O(t \log_t n)$** | one top-down pass of height $O(\log_t n)$; at each level at most one borrow (O(t)) or merge (O(t)) happens before stepping down, and a predecessor/successor swap only continues the same pass. With t fixed at 3 this is O(log n) |
| B-Tree range search | $O(t \log_t n + k)$ | descend to the first key, then an in-order walk over the k matches |
| Hash table find / insert | O(1) average, O(n) worst | one hash, then one short chain; the load factor stays at or below 0.75 |
| Hash table rehash | O(n), amortised O(1) per insert | the bucket array doubles, so each key is moved O(1) times on average |
| Stack push / peek | O(1) amortised / O(1) | `std::vector` push_back and back() |
| Triage push / pop | O(log m) | binary heap of m entries; m is at most arrivals + level changes + handoffs, because every stale entry is popped and dropped once |
| Deterioration pass (per tick) | O(P + d log m) | walks the active patient B-Tree in order (O(P)); each of the d patients who get worse adds one heap push |
| Matching (per tick) | O((a + s) log m) | each assignment a pops one patient and one doctor; s stale entries are skipped once each |
| Shift start / end | O(1) / O(log D) | FIFO queue pop and push; min-heap pop |
| Name-prefix lookup | $O(t \log_t n + k)$ per tree | range search of each B-Tree and of the history index, then one O(1) hash lookup per history match |

On our data the trees stay tiny (the patient tree is at most 2 levels, 3 on the generated data),
so these bounds matter less than keeping the work per tick small and predictable.

### Example (from the real dataset)

This is the first four hours of Day 1 with `data/`, the same run the GUI shows:

1. **06:00** - Dr. Maya Patel (skill 9) starts her shift and is inserted into the doctor B-Tree
   and the available pool; Dr. Sofia Alvarez (00:00-08:00) is already on duty. Sam Lee and Maria
   Garcia arrive together and are seen right away.
2. **06:15** - Robert Chen arrives at level 8 with chest pain, a **fast** decliner. Both doctors
   are busy. The **hash lookup** finds his stack: he is a returning patient, last seen on
   2026-10-02 for high blood pressure.
3. **06:30** - Still waiting, Robert gets worse: level 9. A new triage entry is pushed and the
   old one goes stale.
4. **06:45** - Sam Lee and Maria Garcia are discharged: each is **deleted from the patient
   B-Tree** and their visit is pushed onto a new history stack. Robert reaches **level 10** (red)
   just as Dr. Patel frees up; she takes him first and **peeks** at the top of his stack.
5. **07:45** - Robert is discharged. His chest-pain visit goes on top of his stack (3 visits).
6. **08:00** - Dr. Alvarez's shift ends while Tom Walsh's treatment is **75% done**. She is
   deleted from the doctor B-Tree and Tom goes back into triage. Dr. Daniel Kim starts his shift
   the same tick (popped off the shift queue, his next-day start pushed onto the back) and takes
   Tom, needing only 30 minutes for the rest.
7. **08:30** - A car accident brings in 4 patients at once. Dr. Patel takes Marcus Johnson
   (level 9) and Dr. Kim takes Derek Simmons (level 7): the best doctor gets the most urgent
   patient.
8. **09:15-10:00** - With only two doctors on duty, the queue builds. Emily Davis (slow decliner)
   reaches her 2-hour limit and becomes critical; Kayla Johnson does too at 09:30; and Nina
   Petrova, a **stable** patient who never got worse, hits her 90-minute limit at 10:00. At 10:00
   Dr. Grace Okafor comes on duty and the backlog starts to clear.

By Day 2 13:45 all 67 visits are discharged and the patient B-Tree is empty again.

### Visual component (SFML)

![The Project 4 simulation](docs/screenshot.png)

The window has five areas:

- **Header:** the clock, statistics (waiting, in treatment, discharged, went critical, how many
  times patients got worse, handoffs, average wait, doctors on duty) and the buttons
  **Next tick [Space]**, **+1 hour [H]** and **Auto [A]** (**Up/Down** change the auto speed).
- **Waiting room:** waiting patients in the exact order they will be seen. The condition badge
  is **color coded from green (0) through amber to red (10)**, so you can watch a fast decliner
  change color tick by tick. Each row shows the patient's decline rate and how far they have
  gone (for example `fast 4->7`), how long they have waited, how long until their time limit,
  and a purple "history" tag for returning patients. Critical rows are highlighted red.
  **Click a row** to look that patient up.
- **Doctors:** every doctor's skill (as a bar), shift and status: *Treating X*,
  *Available until 14:00*, or *Off duty - back Day 2 06:00* (from the shift queue).
  **Click a row** to look that doctor up (an off-duty doctor is reported as not in the B-Tree).
- **Event log:** arrivals, deterioration (amber), critical alerts (red), treatments, chart
  peeks and returning patients (purple), handoffs and shift changes, newest first.
- **Right panel, three tabs (Tab key or click):**
  - **Lookup:** type a name prefix (e.g. `Robert`) or a full key
    (`Robert Chen, 1959-04-22`; an age may be typed too and is ignored). It searches the patient and doctor B-Trees (people in the
    hospital now, shown with live status) and the history hash table. A patient's **history card
    lists the visits newest first**, with the top of the stack labelled **TOP**: date, diagnosis,
    levels, treatment, doctor, and follow-up links. An exact search also shows how many B-Tree
    nodes were visited and how many keys were compared in the hash bucket. The results refresh
    every tick, so you can watch someone move from "in the hospital" to "history".
  - **B-Trees:** a live drawing of the doctor and patient B-Trees, level by level, with the
    delete counts (borrows, merges, root shrinks). You can watch nodes merge and the tree shrink
    as patients are discharged, and the doctor tree change at shift changes.
  - **Shifts:** the available-doctor priority queue (best first), the doctors on duty ordered
    by when their shift ends (the min-heap), and the shift-start queue in order.

**Readable at any screen size.** Everything is laid out on a fixed 1320 x 720 canvas, and the
window shows that canvas zoomed to fit the screen: on a 1920 x 1080 monitor it opens at 1.25x,
on a 2560 x 1440 monitor at 1.75x. Text is rendered at the zoomed pixel size and scaled back,
so it gets bigger *and* stays sharp instead of being stretched. `+` and `-` zoom in and out,
`0` goes back to fitting the screen, and `./hospital --scale 1.5` opens at a fixed zoom. Clicks
and scrolling are mapped back to canvas coordinates, so they work at every zoom. We also raised
the smallest text to 12 px and the event log to 14 px with more space between lines.

The screenshot above was taken at 2x zoom, which is how the window looks on a high-resolution
screen. The panels below are cut from screenshots like it at full size, so every label can be
read:

![Waiting room and doctors at Day 1 09:00. Each patient row shows the condition badge, decline rate and progress (slow 4->5), wait time, time limit and a purple history tag; each doctor row shows skill, shift and status.](docs/panel_waiting_doctors.png)

![The event log at Day 1 09:00: arrivals, deterioration (amber), treatments (blue), discharges (green).](docs/panel_log.png)

![The Lookup tab: Robert Chen's history stack, newest visit on top (TOP), with the B-Tree nodes visited and hash keys compared.](docs/panel_lookup.png)

![The Shifts tab at Day 1 13:00: the available-doctor priority queue, the doctors on duty ordered by shift end (min-heap), and the shift-start queue.](docs/panel_shifts.png)

![The B-Trees tab at Day 1 13:00: delete counts and a level-by-level drawing of each tree.](docs/panel_btrees.png)

The console version (`make cli`) runs the same engine with text commands: `w` waiting room,
`d` doctors, `t` shift schedule, `s` statistics, `f` lookup (prints the history stack), and
`u key ; note` to add a follow-up.

### Results on our data

| | `data/` (2 days, 9 doctors) | generated (3 days, 19 doctors) |
| --- | --- | --- |
| Patient visits | 67 (all discharged by Day 2 13:45) | 431 (all discharged by Day 4 02:30) |
| Went critical | 8 | 6 |
| Got worse while waiting | 22 times | 41 times |
| Average wait | 28 min | 21 min |
| Handoffs at shift end | 3 | 27 |
| Returning patients / follow-ups | 17 / 11 | 101 / 35 |
| History table at the end | 60 patients, 80 visits | 400 patients, 561 visits |

### Testing

`make test` runs 7,770 checks: B-Tree insert/search (from Project 3) and delete, the hash
table (including a hash function that puts every key in one bucket, to test chaining), the
stack, dates, deterioration (the proposal's example), skill matching (the Patel/Kim example),
handoffs (including that the treatment progress carries over), three days of shifts (the queue stays in order, "on duty" always matches the clock,
and the doctor B-Tree always holds exactly the doctors on duty), returning patients (including one who comes back after a birthday) and
follow-ups, and a full run of the dataset.

### Limitations and what we would improve

**Limitations of the model.**

- **The numbers are invented.** Decline rates, time limits and the treatment-time formula are
  our own choices, not taken from real ER data, so the results show how the data structures
  behave, not how a real ER performs.
- **Doctors are the only resource.** There are no nurses, beds, rooms or lab tests, and every
  patient needs exactly one doctor. A real ER is often limited by beds, not doctors.
- **Patients only get worse while waiting.** Nobody improves on their own, leaves without being
  seen, or has a treatment that fails. Treatment always ends in a discharge.
- **Time moves in 15-minute steps.** Patients who arrive in the same tick are treated as
  arriving together; finer timing (who walked in first within the 15 minutes) is lost, apart
  from the order in the file.
- **The key is still name + date of birth.** That is enough for our data, but a real hospital
  would use a medical record number: two real people can share a name and a birthday, and a
  misspelled name creates a new history.
- **History is not saved.** Visits made during a run are kept in memory only and are lost when
  the program closes.

**Limitations of the implementation.**

- **Lazy heap updates use extra memory.** Every deterioration pushes a new triage entry, and
  stale entries are only removed when they reach the top. The heap can hold more entries than
  there are waiting patients (bounded by arrivals + level changes + handoffs). This is fine at
  our scale, but a very long run with many fast decliners would carry a lot of dead entries.
- **The deterioration pass is O(P) every tick,** because it walks every active patient, even
  stable ones who can never get worse before their time limit.
- **The hash table only grows.** It never shrinks, and `erase` is unused, because history is
  never deleted.
- **The GUI layout is a fixed canvas.** It now zooms to fit the screen in steps, but the window
  cannot be resized by dragging and the layout does not reflow for very wide or tall screens.

**What we would improve next.**

- Replace the lazy triage heap with an **indexed priority queue** that supports decrease-key
  (a heap plus a patient-to-position map), so each patient has exactly one entry.
- Keep stable patients in a **min-heap by deadline** instead of checking them every tick, so the
  per-tick work depends only on the patients who can actually change.
- Give every patient a **record number** and key the history on it, with name + date of birth
  kept as a secondary index for searches.
- **Save the history** back to `history.csv` when the program closes, so the next run starts
  where this one ended.
- Add **beds** as a second resource and random (Poisson) arrivals, to test the scheduler
  under heavier and less predictable load.

### How the build follows our proposal

| Proposal | What we built |
| --- | --- |
| Patient arrives → active B-Tree + priority queue → gets worse → matched with a doctor on shift → treated → deleted from the B-Tree → visit pushed onto their stack | Steps 1-5 of every tick (see "Time") |
| Delete: leaf, inside node, borrow from a sibling, merge, shrink the root | `BTree::remove`, every case tested (Addition 1) |
| Delete discharged patients from the patient B-Tree and departing doctors from the doctor B-Tree | `Hospital::finishTreatments` and `Hospital::goOffDuty` |
| Sam Lee is discharged, a search for him says "not found", his visit is still in the history | A test (`testDischargeMovesToHistory`) and the example above |
| Highest level first; same level: the one who has waited longest (arrived first) | `TriageOrder` |
| Fast / slow / stable decline rates | `decline` column, `Patient::declinesAt` |
| Push a new entry when a level changes; skip stale entries when popping | `Hospital::pushTriage`, `Hospital::popNextPatient` |
| Patient A (level 4, fast) is level 7 after 3 ticks and is seen before B (level 5) | A test (`testDeterioration`) |
| A queue of doctors in shift-start order; on/off duty at shift start/end | `ShiftScheduler` start queue and end heap |
| Available doctors in a priority queue by skill | `AvailableDoctorOrder` pool |
| Shift ends mid-treatment: patient back to triage and matched again | `Hospital::goOffDuty` (handoffs keep their progress) |
| Dr. Patel and Dr. Kim example | A test (`testSkillMatching`) |
| Stack of visits per patient (date, diagnosis, treatment); peek when the chart is opened | `Stack<Visit>`, `Hospital::assignDoctors` |
| Hash table keyed by name + age + date of birth | `HashTable<PersonKey, Stack<Visit>, PersonKeyHash>`, keyed by **name + date of birth**: we dropped the age because it changes on birthdays (see "Choosing the key") |
| Follow-ups push a new entry instead of editing | `Hospital::recordVisit`, `Hospital::addFollowUp` |
| Lookup panel: type name, age, date of birth, see history newest first | The Lookup tab (the age is now optional) |
| Waiting list color-coded green to red | The waiting room |
| Tasks divided as in the proposal | Section 2 |

---

## 2. What was each team member's contribution?

| Member | Project 4 contribution |
| --- | --- |
| Sydney Renninger | B-Tree delete (all cases, delete statistics) and its tests on both the patient and doctor trees; the Makefile |
| Sameeksha Sharma | ER triage priority queue and the deterioration logic (decline rates, stale-entry handling); the UML class diagram |
| Anh Thu Nguyen | Shift scheduling: the shift-start queue, the shift-end heap, the available-doctor priority queue, and handoffs |
| Long Huynh | Patient history: the hash table, the per-patient stacks, follow-ups, `history.csv`, and the lookup panel / GUI updates |

---

## B-Tree degree (from Project 3)

We kept **t = 3** (`Hospital::kBTreeDegree`): each node holds 2 to 5 keys and has 3 to 6
children. The trees live in memory, so the large `t` used for disk blocks gives no benefit,
and a small `t` keeps the work inside each node cheap. Now that the trees hold only the people
in the hospital, they are smaller than in Project 3: the patient tree is at most 2 levels on
our data and 3 on the generated data. With t = 3, nodes still split, borrow and merge often
enough during a run that you can watch it in the B-Trees tab (a node with only 2 keys has to
borrow or merge before a delete goes into it), so every delete case shows up in a normal run.

---

## Project layout

```text
include/   headers: BTree.h (template, insert/search/delete), HashTable.h, Stack.h (templates),
           History.h, ShiftScheduler.h, PersonKey, Person, Patient, Doctor, Hospital,
           DataLoader, SimTime, Gui
src/       implementation, main.cpp (GUI) and cli_main.cpp (console)
tests/     test_main.cpp
tools/     generate_data.cpp (synthetic data generator)
data/      doctors.csv, patients.csv, history.csv (our own dataset, made up for this project),
           *_large.csv (generated, see below)
docs/      screenshot.png, panel_*.png, UML.png, UML.pdf, UML_overview.pdf, UML_part1-3.pdf, Project3_Report.pdf
Report.pdf this report and the class diagram together, as one PDF
Makefile
UML.md     class diagram (Mermaid)
```

### Data format

```text
doctors.csv   name,age,dob,skill,shift_start,shift_end
patients.csv  name,age,dob,condition,ailment,arrival_day,arrival_time,
              time_limit_min,decline
history.csv   name,age,dob,date,time,diagnosis,treatment,doctor
```

In `patients.csv`, `decline` is `fast`, `slow` or `stable` and may be left out. The same person
may appear on more than one row; each row is one visit. In `history.csv`, `time` may be empty
and `doctor` may be left out.

Dates are `YYYY-MM-DD`; times are `HH:MM`. Lines that start with `#` are comments. All names
and records are fictional and were created by the team for this project.

### Generating more data

`make data` builds `tools/generate_data.cpp` and writes a larger made-up dataset. You can also
run it yourself:

```text
./generate_data [seed] [doctors] [patients] [days] [out_dir]
```

The defaults are seed 201, 19 doctors, 400 patients, 3 days, and `data/`. The same seed always
gives the same files. Besides the Project 3 features (shifts around the clock, mostly mild
patients, group arrivals, repeated name + age pairs), it now gives every patient a decline rate,
brings about 1 in 10 patients back on a later day, and writes `history_large.csv` with earlier
visits for about 1 in 6 patients. Run the GUI on it with `make run-large`.
