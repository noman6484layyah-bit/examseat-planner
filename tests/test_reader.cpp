// Module 1 tests: CSV reading, validation and the 16 edge-case folders.
#include <filesystem>
#include <fstream>
#include <iostream>

#include "check.h"
#include "examseat/CsvReader.h"
#include "examseat/DataLoader.h"
#include "examseat/ExamSession.h"

using namespace examseat;
namespace fs = std::filesystem;

namespace {
const char* kEdge = "test_data/edge/";
const TimeSlot kSlot = TimeSlot::parse("2026-12-10 09:00-12:00");

LoadReport load(const std::string& folder, ExamSession& session) { return loadSession(kEdge + folder, session); }

void write(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
}
}  // namespace

int main() {
    // ---- CSV splitting ----
    CHECK(splitCsvLine("a,b,c").size() == 3);
    CHECK(splitCsvLine("a,,c")[1].empty());
    CHECK(splitCsvLine("\"Khan, Ali\",CS")[0] == "Khan, Ali");
    CHECK(splitCsvLine("\"O'Brien \"\"Bob\"\"\",MA")[0] == "O'Brien \"Bob\"");

    // ---- 01 empty file: clear fatal error ----
    { ExamSession s(kSlot); LoadReport r = load("01_empty_students_file", s);
      CHECK(!r.ok()); CHECK(r.students == 0); }

    // ---- 02 header only: nothing to seat, no error ----
    { ExamSession s(kSlot); LoadReport r = load("02_header_only", s);
      CHECK(r.ok()); CHECK(r.students == 0); CHECK(s.students().empty()); }

    // ---- 03 duplicate roll numbers ----
    { ExamSession s(kSlot); LoadReport r = load("03_duplicate_roll_numbers", s);
      CHECK(r.students == 2); CHECK(r.rejected.size() == 1);
      CHECK(r.rejected[0].find("duplicate") != std::string::npos); }

    // ---- 04 missing fields ----
    { ExamSession s(kSlot); LoadReport r = load("04_missing_fields", s);
      CHECK(r.students == 1); CHECK(r.rejected.size() == 3); CHECK(s.findStudent("S3") != nullptr); }

    // ---- 05 spaces and case are normalised ----
    { ExamSession s(kSlot); LoadReport r = load("05_spaces_and_case", s);
      CHECK(r.students == 2);
      const Student* a = s.findStudent("S1");
      CHECK(a != nullptr);
      if (a) { CHECK(a->course() == "CS"); CHECK(a->name() == "Ali Khan"); } }

    // ---- 06 CRLF, 07 BOM ----
    { ExamSession s(kSlot); LoadReport r = load("06_crlf_line_endings", s);
      CHECK(r.students == 2); CHECK(s.findStudent("S1") && s.findStudent("S1")->course() == "CS"); }
    { ExamSession s(kSlot); LoadReport r = load("07_utf8_bom", s);
      CHECK(r.ok()); CHECK(r.students == 1); }

    // ---- 08 quoted commas ----
    { ExamSession s(kSlot); LoadReport r = load("08_quoted_comma_in_name", s);
      CHECK(r.students == 2);
      CHECK(s.findStudent("S1") && s.findStudent("S1")->name() == "Khan, Ali");
      CHECK(s.findStudent("S2") && s.findStudent("S2")->name() == "O'Brien \"Bob\""); }

    // ---- 09 bad room sizes ----
    { ExamSession s(kSlot); LoadReport r = load("09_bad_room_sizes", s);
      CHECK(r.rooms == 1); CHECK(r.rejected.size() == 3);
      CHECK(s.rooms().size() == 1 && s.rooms()[0]->name() == "D"); }

    // ---- 10 single student, 11-14 load counts ----
    { ExamSession s(kSlot); CHECK(load("10_single_student", s).students == 1); }
    { ExamSession s(kSlot); LoadReport r = load("11_one_huge_course", s); CHECK(r.students == 20); CHECK(r.rooms == 3); }
    { ExamSession s(kSlot); LoadReport r = load("12_exact_capacity", s); CHECK(r.students == 6); CHECK(r.rooms == 1); }
    { ExamSession s(kSlot); LoadReport r = load("13_one_over_capacity", s); CHECK(r.students == 7); }
    { ExamSession s(kSlot); LoadReport r = load("14_fewer_invigilators_than_rooms", s);
      CHECK(r.students == 12); CHECK(r.rooms == 2); CHECK(r.invigilators == 1); }

    // ---- 15 invalid invigilator slots ----
    { ExamSession s(kSlot); LoadReport r = load("15_invalid_slot_format", s);
      CHECK(r.invigilators == 1); CHECK(r.rejected.size() == 2); }

    // ---- 16 invigilators exist but do not cover the slot ----
    { ExamSession s(kSlot); LoadReport r = load("16_invigilator_not_available", s);
      CHECK(r.invigilators == 2);
      bool any = false;
      for (const auto& inv : s.invigilators()) any = any || inv->isAvailableFor(kSlot);
      CHECK(!any); }

    // ---- files written by the tests ----
    const fs::path tmp = "test_output/reader";
    fs::remove_all(tmp);

    // missing file -> fatal error, no crash
    { ExamSession s(kSlot); LoadReport r = loadSession((tmp / "nowhere").string(), s);
      CHECK(!r.ok()); CHECK(r.fatalErrors.size() >= 1); }

    // missing column -> fatal error
    write(tmp / "nocol" / "students.csv", "roll_no,name\nS1,Ali\n");
    write(tmp / "nocol" / "rooms.csv", "room,rows,cols,type\nA,2,2,LectureHall\n");
    write(tmp / "nocol" / "invigilators.csv", "id,name,slots\n");
    { ExamSession s(kSlot); LoadReport r = loadSession((tmp / "nocol").string(), s); CHECK(!r.ok()); }

    // broken seats are parsed (1-based in the file) and respected
    write(tmp / "broken" / "students.csv", "roll_no,name,course\nS1,Ali,CS\n");
    write(tmp / "broken" / "rooms.csv", "room,rows,cols,type,broken_seats\nA,3,3,LectureHall,1:1;3:3\nB,2,2,ComputerLab,9:9\n");
    write(tmp / "broken" / "invigilators.csv", "id,name,slots\n");
    { ExamSession s(kSlot); LoadReport r = loadSession((tmp / "broken").string(), s);
      CHECK(r.rooms == 1); CHECK(r.rejected.size() == 1);
      CHECK(!s.rooms()[0]->isAvailable(0, 0)); CHECK(!s.rooms()[0]->isAvailable(2, 2));
      CHECK(s.rooms()[0]->isAvailable(1, 1)); }

    // rejected rows are written to a file
    { ExamSession s(kSlot); LoadReport r = load("04_missing_fields", s);
      CHECK(writeRejectedRows(r, (tmp / "out" / "rejected_rows.txt").string()));
      std::ifstream in(tmp / "out" / "rejected_rows.txt"); std::string line; int lines = 0;
      while (std::getline(in, line)) ++lines;
      CHECK(lines >= 3); }

    // the shipped sample dataset loads cleanly
    { ExamSession s(kSlot); LoadReport r = loadSession("data/sample", s);
      CHECK(r.ok()); CHECK(r.rejected.empty()); CHECK(r.students == 188); CHECK(r.rooms == 5); CHECK(r.invigilators == 10); }

    return finish("test_reader");
}
