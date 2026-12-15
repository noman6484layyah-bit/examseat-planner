#pragma once
#include <string>
#include <vector>

#include "examseat/ExamSession.h"

namespace examseat {

// What happened while loading the three input files.
struct LoadReport {
    int students = 0;
    int rooms = 0;
    int invigilators = 0;
    std::vector<std::string> fatalErrors;   // a file is missing, empty, or lacks a required column
    std::vector<std::string> rejected;      // one line per bad data row, with the reason
    bool ok() const { return fatalErrors.empty(); }
};

// MODULE 1: loads students.csv, rooms.csv and invigilators.csv from `folder` into `session`.
// Bad rows are rejected with a reason and the run continues (docs/SPEC.md section 4).
LoadReport loadSession(const std::string& folder, ExamSession& session);

// Writes the rejected rows (and fatal errors) to a text file. Creates the folder if needed.
bool writeRejectedRows(const LoadReport& report, const std::string& path);

}  // namespace examseat
