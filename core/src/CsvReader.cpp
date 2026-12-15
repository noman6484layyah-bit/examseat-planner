#include "examseat/CsvReader.h"

#include <cctype>
#include <fstream>

#include "examseat/StringUtil.h"

namespace examseat {

int CsvTable::columnIndex(const std::string& name) const {
    for (std::size_t i = 0; i < header.size(); ++i)
        if (header[i] == name) return static_cast<int>(i);
    return -1;
}

std::vector<std::string> splitCsvLine(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    bool inQuotes = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char ch = line[i];
        if (ch == '"') {
            if (inQuotes && i + 1 < line.size() && line[i + 1] == '"') {
                current += '"';          // "" inside quotes = one quote character
                ++i;
            } else {
                inQuotes = !inQuotes;    // opening or closing quote
            }
        } else if (ch == ',' && !inQuotes) {
            fields.push_back(trim(current));
            current.clear();
        } else {
            current += ch;
        }
    }
    fields.push_back(trim(current));
    return fields;
}

static std::string toLower(std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

bool readCsvFile(const std::string& path, CsvTable& table, std::string& error) {
    table = CsvTable();
    std::ifstream in(path);
    if (!in) {
        error = "cannot open file '" + path + "'";
        return false;
    }
    std::string line;
    int lineNumber = 0;
    bool haveHeader = false;
    while (std::getline(in, line)) {
        ++lineNumber;
        if (lineNumber == 1 && line.size() >= 3 && line.compare(0, 3, "\xEF\xBB\xBF") == 0)
            line.erase(0, 3);                                   // UTF-8 byte order mark
        std::string cleaned = trim(line);                       // also removes a trailing \r
        if (cleaned.empty()) continue;                          // blank line
        std::vector<std::string> fields = splitCsvLine(cleaned);
        if (!haveHeader) {
            for (std::string& f : fields) f = toLower(f);
            table.header = fields;
            haveHeader = true;
        } else {
            CsvRow row;
            row.lineNumber = lineNumber;
            row.raw = cleaned;
            row.fields = fields;
            table.rows.push_back(row);
        }
    }
    if (!haveHeader) {
        error = "file '" + path + "' is empty (no header line)";
        return false;
    }
    return true;
}

}  // namespace examseat
