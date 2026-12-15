#include "examseat/DataLoader.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <utility>

#include "examseat/CsvReader.h"
#include "examseat/StringUtil.h"

namespace examseat {
namespace {

const int kMaxRoomSize = 200;   // sanity limit for rows and cols

std::string fieldAt(const CsvRow& row, int index) {
    if (index < 0 || index >= static_cast<int>(row.fields.size())) return "";
    return row.fields[static_cast<std::size_t>(index)];
}

void reject(LoadReport& report, const std::string& file, const CsvRow& row, const std::string& why) {
    report.rejected.push_back(file + " line " + std::to_string(row.lineNumber) + ": " + why +
                              "   [row: " + row.raw + "]");
}

// Opens one csv file and checks the required columns. Fatal problems go to the report.
bool openTable(const std::string& folder, const std::string& file,
               const std::vector<std::string>& required, CsvTable& table, LoadReport& report) {
    std::string error;
    if (!readCsvFile(folder + "/" + file, table, error)) {
        report.fatalErrors.push_back(file + ": " + error);
        return false;
    }
    bool ok = true;
    for (const std::string& name : required)
        if (table.columnIndex(name) < 0) {
            report.fatalErrors.push_back(file + ": missing required column '" + name + "'");
            ok = false;
        }
    return ok;
}

// Whole number only (no sign, no decimals, no letters). Returns false otherwise.
bool parseWholeNumber(const std::string& s, int& out) {
    if (s.empty() || s.size() > 6) return false;
    int v = 0;
    for (char ch : s) {
        if (ch < '0' || ch > '9') return false;
        v = v * 10 + (ch - '0');
    }
    out = v;
    return true;
}

// Plan files are tab separated, so ids and room names may not contain a tab.
bool hasTab(const std::string& s) { return s.find('\t') != std::string::npos; }

std::vector<std::string> splitOn(const std::string& s, char sep) {
    std::vector<std::string> parts;
    std::string current;
    for (char ch : s) {
        if (ch == sep) { parts.push_back(trim(current)); current.clear(); }
        else current += ch;
    }
    parts.push_back(trim(current));
    return parts;
}

void loadStudents(const std::string& folder, ExamSession& session, LoadReport& report) {
    const std::string file = "students.csv";
    CsvTable t;
    if (!openTable(folder, file, {"roll_no", "name", "course"}, t, report)) return;
    int iRoll = t.columnIndex("roll_no"), iName = t.columnIndex("name"), iCourse = t.columnIndex("course");
    for (const CsvRow& row : t.rows) {
        std::string roll = fieldAt(row, iRoll), name = fieldAt(row, iName), course = fieldAt(row, iCourse);
        if (roll.empty()) { reject(report, file, row, "missing roll_no"); continue; }
        if (name.empty()) { reject(report, file, row, "missing name"); continue; }
        if (course.empty()) { reject(report, file, row, "missing course"); continue; }
        if (hasTab(roll)) { reject(report, file, row, "roll_no contains a tab character"); continue; }
        try {
            auto student = std::make_unique<Student>(roll, name, course);
            std::string id = student->id();
            if (session.addStudent(std::move(student))) ++report.students;
            else reject(report, file, row, "duplicate roll number '" + id + "'");
        } catch (const std::invalid_argument& e) {
            reject(report, file, row, e.what());
        }
    }
}

void loadRooms(const std::string& folder, ExamSession& session, LoadReport& report) {
    const std::string file = "rooms.csv";
    CsvTable t;
    if (!openTable(folder, file, {"room", "rows", "cols", "type"}, t, report)) return;
    int iRoom = t.columnIndex("room"), iRows = t.columnIndex("rows"), iCols = t.columnIndex("cols");
    int iType = t.columnIndex("type"), iBroken = t.columnIndex("broken_seats");
    for (const CsvRow& row : t.rows) {
        std::string name = fieldAt(row, iRoom);
        if (name.empty()) { reject(report, file, row, "missing room name"); continue; }
        if (hasTab(name)) { reject(report, file, row, "room name contains a tab character"); continue; }
        int rows = 0, cols = 0;
        if (!parseWholeNumber(fieldAt(row, iRows), rows) || rows < 1 || rows > kMaxRoomSize) {
            reject(report, file, row, "rows '" + fieldAt(row, iRows) + "' must be a whole number from 1 to 200");
            continue;
        }
        if (!parseWholeNumber(fieldAt(row, iCols), cols) || cols < 1 || cols > kMaxRoomSize) {
            reject(report, file, row, "cols '" + fieldAt(row, iCols) + "' must be a whole number from 1 to 200");
            continue;
        }
        std::string type;
        for (char ch : fieldAt(row, iType))
            if (ch != ' ') type += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (type != "lecturehall" && type != "computerlab") {
            reject(report, file, row, "unknown room type '" + fieldAt(row, iType) + "' (use LectureHall or ComputerLab)");
            continue;
        }
        // broken_seats: "row:col;row:col", numbered from 1 in the file
        std::vector<std::pair<int, int>> broken;
        bool badBroken = false;
        for (const std::string& token : splitOn(fieldAt(row, iBroken), ';')) {
            if (token.empty()) continue;
            std::vector<std::string> rc = splitOn(token, ':');
            int br = 0, bc = 0;
            if (rc.size() != 2 || !parseWholeNumber(rc[0], br) || !parseWholeNumber(rc[1], bc) ||
                br < 1 || br > rows || bc < 1 || bc > cols) {
                reject(report, file, row, "broken seat '" + token + "' is not row:col inside the room");
                badBroken = true;
                break;
            }
            broken.push_back({br - 1, bc - 1});
        }
        if (badBroken) continue;
        std::unique_ptr<Room> room;
        if (type == "lecturehall") room = std::make_unique<LectureHall>(name, rows, cols);
        else room = std::make_unique<ComputerLab>(name, rows, cols);
        for (const auto& b : broken) room->markBroken(b.first, b.second);
        std::string roomName = room->name();
        if (session.addRoom(std::move(room))) ++report.rooms;
        else reject(report, file, row, "duplicate room name '" + roomName + "'");
    }
}

void loadInvigilators(const std::string& folder, ExamSession& session, LoadReport& report) {
    const std::string file = "invigilators.csv";
    CsvTable t;
    if (!openTable(folder, file, {"id", "name", "slots"}, t, report)) return;
    int iId = t.columnIndex("id"), iName = t.columnIndex("name"), iSlots = t.columnIndex("slots");
    for (const CsvRow& row : t.rows) {
        std::string id = fieldAt(row, iId), name = fieldAt(row, iName), slots = fieldAt(row, iSlots);
        if (id.empty()) { reject(report, file, row, "missing id"); continue; }
        if (name.empty()) { reject(report, file, row, "missing name"); continue; }
        if (hasTab(id)) { reject(report, file, row, "id contains a tab character"); continue; }
        std::vector<TimeSlot> windows;
        bool bad = false;
        for (const std::string& token : splitOn(slots, ';')) {
            if (token.empty()) continue;
            try {
                windows.push_back(TimeSlot::parse(token));
            } catch (const std::invalid_argument& e) {
                reject(report, file, row, e.what());
                bad = true;
                break;
            }
        }
        if (bad) continue;
        if (windows.empty()) { reject(report, file, row, "no availability slots"); continue; }
        try {
            auto inv = std::make_unique<Invigilator>(id, name);
            for (const TimeSlot& w : windows) inv->addAvailability(w);
            std::string normalised = inv->id();
            if (session.addInvigilator(std::move(inv))) ++report.invigilators;
            else reject(report, file, row, "duplicate invigilator id '" + normalised + "'");
        } catch (const std::invalid_argument& e) {
            reject(report, file, row, e.what());
        }
    }
}

}  // namespace

LoadReport loadSession(const std::string& folder, ExamSession& session) {
    LoadReport report;
    loadStudents(folder, session, report);
    loadRooms(folder, session, report);
    loadInvigilators(folder, session, report);
    return report;
}

bool writeRejectedRows(const LoadReport& report, const std::string& path) {
    std::error_code ec;
    std::filesystem::path p(path);
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
    std::ofstream out(path);
    if (!out) return false;
    out << "ExamSeat load report\n";
    out << "Loaded: " << report.students << " students, " << report.rooms << " rooms, "
        << report.invigilators << " invigilators\n";
    out << "Fatal errors: " << report.fatalErrors.size() << "\n";
    for (const std::string& e : report.fatalErrors) out << "  " << e << "\n";
    out << "Rejected rows: " << report.rejected.size() << "\n";
    for (const std::string& r : report.rejected) out << "  " << r << "\n";
    return static_cast<bool>(out);
}

}  // namespace examseat
