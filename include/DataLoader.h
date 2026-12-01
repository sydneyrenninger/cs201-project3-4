// DataLoader.h
//
// Contributors:
//   Project 4: Sameeksha Sharma (decline column), Long Huynh (history.csv loader)
//
// Reads the CSV datasets in data/. Lines that are blank or start with '#'
// are ignored; the first non-comment line is the header row.
//
// doctors.csv : name,age,dob,skill,shift_start,shift_end
// patients.csv: name,age,dob,condition,ailment,arrival_day,arrival_time,time_limit_min[,decline]
//               decline is fast, slow or stable. If the column is left out it
//               is worked out from the time limit (see defaultDeclineRate).
//               The same person may appear on several rows: each row is a visit.
// history.csv : name,age,dob,date,time,diagnosis,treatment[,doctor]
//               visits from before the simulation; time may be empty
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Doctor.h"
#include "History.h"
#include "Patient.h"

namespace dataloader {

// Both functions throw std::runtime_error with the file name and line number
// if the file cannot be opened or a row is malformed.
std::vector<std::unique_ptr<Doctor>> loadDoctors(const std::string& path);
std::vector<std::unique_ptr<Patient>> loadPatients(const std::string& path);
std::vector<HistoryRecord> loadHistory(const std::string& path);

// Decline rate for a row with no decline column: patients who must be seen
// within an hour decline fast, within three hours slowly, the rest are stable.
DeclineRate defaultDeclineRate(int timeLimitMinutes);

}  // namespace dataloader
