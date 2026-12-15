#pragma once
#include <string>
#include <vector>

namespace examseat {

struct CsvRow {
    int lineNumber = 0;                 // 1-based line in the file, for error messages
    std::string raw;                    // the line as read (trimmed), for rejected_rows.txt
    std::vector<std::string> fields;    // already trimmed
};

struct CsvTable {
    std::vector<std::string> header;    // lower-cased and trimmed
    std::vector<CsvRow> rows;
    int columnIndex(const std::string& name) const;   // -1 if the column does not exist
};

// Splits ONE csv line. A comma inside "double quotes" stays part of the field and
// two quotes ("") inside quotes mean one quote character. Fields are trimmed.
std::vector<std::string> splitCsvLine(const std::string& line);

// Reads a whole csv file. Handles Windows line endings, a UTF-8 BOM and blank lines.
// Returns false and sets `error` if the file cannot be opened or has no header line.
bool readCsvFile(const std::string& path, CsvTable& table, std::string& error);

}  // namespace examseat
