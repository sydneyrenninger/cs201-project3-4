// cli_main.cpp
//
// Contributors:
//   Shared by the team (console front end for the same engine)
//
// Console version of the simulation. It uses the same Hospital engine as the
// SFML GUI and is handy for quick testing or on machines without SFML.
//
//   ./hospital_cli                      interactive (press Enter to advance)
//   ./hospital_cli --run 96             run 96 ticks, print the log and a summary
//   ./hospital_cli doctors.csv patients.csv [history.csv] [--run N]
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

#include "Hospital.h"

namespace {

std::size_t printedLines = 0;   // how much of the event log is already on screen

void printNewLogLines(const Hospital& h) {
    const auto& log = h.log();
    // The log is capped, so if lines were dropped just print what is left.
    if (printedLines > log.size()) printedLines = 0;
    for (std::size_t i = printedLines; i < log.size(); ++i) std::cout << log[i] << '\n';
    printedLines = log.size();
}

void printWaiting(const Hospital& h) {
    auto waiting = h.waitingInPriorityOrder();
    std::cout << "Waiting room (" << waiting.size() << ", in the order they will be seen):\n";
    for (const Patient* p : waiting) {
        std::cout << "  level " << std::setw(2) << p->condition() << " (arrived " << p->initialCondition() << ", "
                  << std::setw(6) << toString(p->declineRate()) << ")  " << std::left << std::setw(18) << p->name()
                  << std::right << " waited " << std::setw(7) << simtime::formatDuration(p->ticksWaited(h.tick()));
        if (p->isCritical()) std::cout << "  CRITICAL";
        else
            std::cout << "  critical in " << simtime::formatDuration(p->ticksUntilCritical(h.tick()));
        std::cout << "  (" << p->ailment() << ")" << (p->isReturning() ? " [returning]" : "") << '\n';
    }
}

void printDoctors(const Hospital& h) {
    std::cout << "Doctors:\n";
    for (const auto& d : h.doctors()) {
        std::cout << "  Dr. " << std::left << std::setw(15) << d->name() << std::right << " skill " << std::setw(2)
                  << d->skill() << "  " << d->shiftString() << "  ";
        if (d->isBusy())
            std::cout << "treating " << d->currentPatient()->name() << " ("
                      << simtime::formatDuration(d->ticksRemaining()) << " left)";
        else if (d->onDuty())
            std::cout << "available";
        else {
            int next = h.scheduler().nextStartFor(d.get());
            std::cout << "off duty";
            if (next >= 0) std::cout << ", next shift " << simtime::formatClock(next);
        }
        std::cout << '\n';
    }
}

void printShifts(const Hospital& h) {
    std::cout << "Available doctor pool (highest skill first):\n";
    for (const Doctor* d : h.availableDoctorsInPriorityOrder())
        std::cout << "  Dr. " << d->name() << " (skill " << d->skill() << ")\n";
    std::cout << "On duty, shift ends (min-heap, soonest first):\n";
    for (const ShiftEvent& e : h.scheduler().upcomingEnds())
        std::cout << "  " << simtime::formatClock(e.tick) << "  Dr. " << e.doctor->name() << '\n';
    std::cout << "Upcoming shift starts (queue, front first):\n";
    for (const ShiftEvent& e : h.scheduler().upcomingStarts())
        std::cout << "  " << simtime::formatClock(e.tick) << "  Dr. " << e.doctor->name() << " ("
                  << e.doctor->shiftString() << ")\n";
}

void printStats(const Hospital& h) {
    HospitalStats s = h.stats();
    std::cout << h.clock() << " | waiting " << s.waiting << " | in treatment " << s.inTreatment << " | discharged "
              << s.discharged << " | not arrived " << s.notYetArrived << " | went critical " << s.wentCritical
              << " | avg wait " << std::fixed << std::setprecision(0)
              << s.averageWaitTicks * simtime::kMinutesPerTick << " min"
              << " | doctors on duty " << s.doctorsOnDuty << '\n';
    std::cout << "Got worse " << s.deteriorations << " times | handoffs at shift end " << s.handoffs
              << " | returning patients " << s.returningPatients << " | follow-ups " << s.followUps << '\n';
    const auto& pt = h.patientTree();
    const auto& dt = h.doctorTree();
    std::cout << "Patient B-Tree (active): " << pt.size() << " keys, height " << pt.height() << ", "
              << pt.nodeCount() << " nodes; deletes " << pt.deleteStats().deletes << " (borrows "
              << pt.deleteStats().borrows << ", merges " << pt.deleteStats().merges << ", root shrinks "
              << pt.deleteStats().rootShrinks << ").\n";
    std::cout << "Doctor B-Tree (on duty): " << dt.size() << " keys, height " << dt.height() << "; deletes "
              << dt.deleteStats().deletes << ".\n";
    const auto& ht = h.history();
    std::cout << "History hash table: " << s.historyPatients << " patients, " << s.historyVisits << " visits, "
              << ht.bucketCount() << " buckets, load " << std::setprecision(2) << ht.loadFactor()
              << ", longest chain " << ht.longestChain() << ".\n"
              << std::setprecision(6);
    std::cout.unsetf(std::ios::fixed);
}

void printHistory(const HistoryMatch& m) {
    std::cout << "  History of " << m.key.toString() << " (" << m.visits->size()
              << " visit(s), latest first; the first line is the top of the stack):\n";
    for (std::size_t i = 0; i < m.visits->size(); ++i)
        std::cout << "    " << (i == 0 ? "TOP " : "    ") << describeVisit(m.visits->fromTop(i)) << '\n';
}

void printLookup(const Hospital& h, const std::string& query) {
    LookupResult r = h.lookup(query);
    std::cout << r.message;
    if (r.exact)
        std::cout << " (patient B-Tree: " << r.patientNodesVisited << " node(s) visited; history hash table: "
                  << r.historyKeysCompared << " key(s) compared)";
    std::cout << '\n';
    for (const Patient* p : r.patients) {
        std::cout << "  In hospital: patient " << p->key().toString() << " - " << toString(p->status()) << ", level "
                  << p->condition() << ", " << p->ailment() << ", " << toString(p->declineRate()) << " decline";
        if (p->doctor()) std::cout << ", with Dr. " << p->doctor()->name();
        std::cout << '\n';
    }
    for (const Doctor* d : r.doctors)
        std::cout << "  On duty: Dr. " << d->key().toString() << " - skill " << d->skill() << ", shift "
                  << d->shiftString() << ", patients seen " << d->patientsSeen() << '\n';
    for (const HistoryMatch& m : r.histories) printHistory(m);
}

void printHelp() {
    std::cout << "Commands:\n"
                 "  [Enter] or n     advance one tick (15 minutes)\n"
                 "  n <k>            advance k ticks\n"
                 "  w                show the waiting room in priority order\n"
                 "  d                show doctors\n"
                 "  t                show the shift schedule (queue, end heap, available pool)\n"
                 "  s                show statistics\n"
                 "  f <query>        look up: a name prefix, or name, YYYY-MM-DD (shows history)\n"
                 "  u <key> ; <note> add a follow-up, e.g.  u Sam Lee, 1992-02-14 ; cast removed\n"
                 "  h                help\n"
                 "  q                quit\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    std::string doctorsCsv = "data/doctors.csv";
    std::string patientsCsv = "data/patients.csv";
    std::string historyCsv = "data/history.csv";
    int runTicks = -1;

    int positional = 0;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--run" && i + 1 < argc) {
            runTicks = std::stoi(argv[++i]);
        } else if (positional == 0) {
            doctorsCsv = arg;
            historyCsv = "";   // custom data: history only if given
            ++positional;
        } else if (positional == 1) {
            patientsCsv = arg;
            ++positional;
        } else if (positional == 2) {
            historyCsv = arg;
            ++positional;
        }
    }

    std::unique_ptr<Hospital> hospital;
    try {
        hospital = Hospital::fromFiles(doctorsCsv, patientsCsv, historyCsv);
    } catch (const std::exception& e) {
        std::cerr << "Error loading data: " << e.what() << '\n';
        return 1;
    }
    Hospital& h = *hospital;

    if (runTicks >= 0) {   // batch mode
        h.advance(runTicks);
        printNewLogLines(h);
        std::cout << '\n';
        printStats(h);
        return 0;
    }

    std::cout << "Nota Hospital ER simulation (console). Each tick is " << simtime::kMinutesPerTick
              << " minutes.\n";
    printHelp();
    printNewLogLines(h);

    std::string line;
    while (true) {
        std::cout << '\n' << h.clock() << " > " << std::flush;
        if (!std::getline(std::cin, line)) break;
        std::istringstream in(line);
        std::string cmd;
        in >> cmd;
        if (cmd.empty() || cmd == "n") {
            int k = 1;
            in >> k;
            h.advance(k < 1 ? 1 : k);
            printNewLogLines(h);
            if (h.finished()) std::cout << "All patients have been treated and discharged.\n";
        } else if (cmd == "w") {
            printWaiting(h);
        } else if (cmd == "d") {
            printDoctors(h);
        } else if (cmd == "t") {
            printShifts(h);
        } else if (cmd == "s") {
            printStats(h);
        } else if (cmd == "f") {
            std::string rest;
            std::getline(in, rest);
            printLookup(h, rest);
        } else if (cmd == "u") {
            std::string rest;
            std::getline(in, rest);
            std::size_t semi = rest.find(';');
            std::string message;
            if (semi == std::string::npos) {
                message = "Use: u name, YYYY-MM-DD ; note";
            } else {
                h.addFollowUp(rest.substr(0, semi), rest.substr(semi + 1), &message);
                printNewLogLines(h);
            }
            std::cout << message << '\n';
        } else if (cmd == "q") {
            break;
        } else {
            printHelp();
        }
    }
    return 0;
}
