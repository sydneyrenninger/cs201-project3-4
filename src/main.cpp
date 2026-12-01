// main.cpp
//
// Contributors:
//   GUI entry point: Long Huynh
//
// Entry point for the SFML version of the Nota Hospital simulation.
//
//   ./hospital                                    data/doctors.csv, data/patients.csv, data/history.csv
//   ./hospital doctors.csv patients.csv [history.csv]   other data files (history is optional)
//   ./hospital --scale 1.5 ...                    open at a fixed zoom (default: fit the screen)
#include <iostream>
#include <string>
#include <vector>

#include "Gui.h"
#include "Hospital.h"

int main(int argc, char* argv[]) {
    float scale = 0.f;   // 0 = fit the screen
    std::vector<std::string> files;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--scale" && i + 1 < argc) {
            try {
                scale = std::stof(argv[++i]);
            } catch (const std::exception&) {
                std::cerr << "--scale needs a number, e.g. --scale 1.5\n";
                return 1;
            }
        } else {
            files.push_back(arg);
        }
    }
    std::string doctorsCsv = files.size() > 0 ? files[0] : "data/doctors.csv";
    std::string patientsCsv = files.size() > 1 ? files[1] : "data/patients.csv";
    std::string historyCsv = files.size() > 2 ? files[2] : (!files.empty() ? "" : "data/history.csv");

    std::unique_ptr<Hospital> hospital;
    try {
        hospital = Hospital::fromFiles(doctorsCsv, patientsCsv, historyCsv);
    } catch (const std::exception& e) {
        std::cerr << "Error loading data: " << e.what() << '\n';
        return 1;
    }

    HospitalGui gui(*hospital, scale);
    return gui.run();
}
