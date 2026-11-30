// main.cpp
// Entry point for the SFML version of the Nota Hospital simulation.
//
//   ./hospital                                    data/doctors.csv, data/patients.csv, data/history.csv
//   ./hospital doctors.csv patients.csv [history.csv]   other data files (history is optional)
#include <iostream>

#include "Gui.h"
#include "Hospital.h"

int main(int argc, char* argv[]) {
    std::string doctorsCsv = argc > 1 ? argv[1] : "data/doctors.csv";
    std::string patientsCsv = argc > 2 ? argv[2] : "data/patients.csv";
    std::string historyCsv = argc > 3 ? argv[3] : (argc > 1 ? "" : "data/history.csv");

    std::unique_ptr<Hospital> hospital;
    try {
        hospital = Hospital::fromFiles(doctorsCsv, patientsCsv, historyCsv);
    } catch (const std::exception& e) {
        std::cerr << "Error loading data: " << e.what() << '\n';
        return 1;
    }

    HospitalGui gui(*hospital);
    return gui.run();
}
