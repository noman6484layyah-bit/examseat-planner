// Module 2 + persistence tests: column-rule seating, the rule checker and plan files.
#include <filesystem>
#include <fstream>
#include <iostream>

#include "check.h"
#include "examseat/ConflictChecker.h"
#include "examseat/DataLoader.h"
#include "examseat/ExamSession.h"
#include "examseat/FilePlanRepository.h"
#include "examseat/SeatingPlanner.h"

using namespace examseat;
namespace fs = std::filesystem;

namespace {
const TimeSlot kSlot = TimeSlot::parse("2026-12-10 09:00-12:00");

PlanResult plan(const std::string& edgeFolder, ExamSession& session) {
    loadSession("test_data/edge/" + edgeFolder, session);
    return ColumnPlanner().generate(session);
}
}  // namespace

int main() {
    // ---- edge 12: 4 CS + 2 MA in one 2x3 room fits exactly ----
    { ExamSession s(kSlot); PlanResult r = plan("12_exact_capacity", s);
      CHECK(r.plan.seats().size() == 6); CHECK(r.unseated.empty()); CHECK(r.roomsUsed == 1);
      CHECK(findColumnConflicts(s).empty()); }

    // ---- edge 13: one student too many is reported, not crashed on ----
    { ExamSession s(kSlot); PlanResult r = plan("13_one_over_capacity", s);
      CHECK(r.plan.seats().size() == 6); CHECK(r.unseated.size() == 1);
      CHECK(findColumnConflicts(s).empty()); }

    // ---- edge 11: one huge course -> 12 seated, 8 not seated, spacer columns used ----
    { ExamSession s(kSlot); PlanResult r = plan("11_one_huge_course", s);
      CHECK(r.plan.seats().size() == 12); CHECK(r.unseated.size() == 8);
      CHECK(r.spacerColumns == 3); CHECK(findColumnConflicts(s).empty()); }

    // ---- edge 10: single student ----
    { ExamSession s(kSlot); PlanResult r = plan("10_single_student", s);
      CHECK(r.plan.seats().size() == 1); CHECK(r.unseated.empty()); }

    // ---- no rooms / no students do not crash ----
    { ExamSession s(kSlot); PlanResult r = plan("02_header_only", s); CHECK(r.plan.seats().empty()); }
    { ExamSession s(kSlot); PlanResult r = plan("09_bad_room_sizes", s);       // only a 1x1 room
      CHECK(r.plan.seats().size() == 1); }

    // ---- the checker really catches violations (hand-made bad room) ----
    { ExamSession s(kSlot);
      s.addStudent(std::make_unique<Student>("A1", "A One", "CS"));
      s.addStudent(std::make_unique<Student>("A2", "A Two", "CS"));
      s.addStudent(std::make_unique<Student>("B1", "B One", "EE"));
      s.addRoom(std::make_unique<LectureHall>("X", 2, 3));
      Room& room = *s.rooms()[0];
      CHECK(room.place(*s.findStudent("A1"), 0, 0));
      CHECK(room.place(*s.findStudent("A2"), 0, 1));     // same group in the neighbouring column
      CHECK(findColumnConflicts(room).size() >= 1);
      room.clearAllSeats();
      CHECK(room.place(*s.findStudent("A1"), 0, 0));
      CHECK(room.place(*s.findStudent("B1"), 1, 0));     // two groups in one column
      CHECK(findColumnConflicts(room).size() >= 1);
      room.clearAllSeats();
      CHECK(findColumnConflicts(room).empty()); }

    // ---- sample dataset: everyone seated, rule check passes, deterministic ----
    { ExamSession a(kSlot), b(kSlot);
      loadSession("data/sample", a); loadSession("data/sample", b);
      PlanResult ra = ColumnPlanner().generate(a), rb = ColumnPlanner().generate(b);
      CHECK(ra.plan.seats().size() == 188); CHECK(ra.unseated.empty());
      CHECK(findColumnConflicts(a).empty());
      CHECK(ra.plan.seats().size() == rb.plan.seats().size());
      bool same = true;
      for (std::size_t i = 0; i < ra.plan.seats().size(); ++i) {
          const SeatAssignment& x = ra.plan.seats()[i]; const SeatAssignment& y = rb.plan.seats()[i];
          same = same && x.studentId == y.studentId && x.roomName == y.roomName && x.row == y.row && x.col == y.col;
      }
      CHECK(same);
      // generating twice on the same session must also work (it clears old seats first)
      PlanResult again = ColumnPlanner().generate(a);
      CHECK(again.plan.seats().size() == 188); }

    // ---- persistence: save and load back ----
    const fs::path dir = "test_output/plans";
    fs::remove_all(dir);
    { ExamSession s(kSlot); loadSession("data/sample", s);
      PlanResult r = ColumnPlanner().generate(s);
      FilePlanRepository repo(dir.string());
      CHECK(repo.versions().empty());
      CHECK(repo.save(r.plan) == 1);
      CHECK(repo.save(r.plan) == 2);                    // a second save never overwrites version 1
      CHECK(repo.versions().size() == 2);
      SeatingPlan back = repo.load(1);
      CHECK(back.slot().toString() == r.plan.slot().toString());
      CHECK(back.seats().size() == r.plan.seats().size());
      bool equal = true;
      for (std::size_t i = 0; i < back.seats().size(); ++i) {
          const SeatAssignment& x = back.seats()[i]; const SeatAssignment& y = r.plan.seats()[i];
          equal = equal && x.studentId == y.studentId && x.roomName == y.roomName && x.row == y.row && x.col == y.col;
      }
      CHECK(equal);
      CHECK(back.findStudent("CS14-001") != nullptr);

      // a plan with duties survives the round trip too
      SeatingPlan withDuty(kSlot);
      CHECK(withDuty.addSeat("S1", "A", 0, 0)); CHECK(withDuty.addDuty("I001", "A"));
      int v = repo.save(withDuty);
      SeatingPlan loadedDuty = repo.load(v);
      CHECK(loadedDuty.duties().size() == 1); CHECK(loadedDuty.dutyForRoom("A") != nullptr);

      // bad version numbers
      bool outOfRange = false;
      try { repo.load(99); } catch (const std::out_of_range&) { outOfRange = true; }
      CHECK(outOfRange);

      // tabs would corrupt the file format, so saving refuses them
      SeatingPlan bad(kSlot);
      bad.addSeat("S1", "Room\tA", 0, 0);
      bool refused = false;
      try { repo.save(bad); } catch (const std::runtime_error&) { refused = true; }
      CHECK(refused); }

    // ---- a corrupt file is reported, not crashed on ----
    { std::ofstream(dir / "plan_v50.txt") << "garbage\n";   // version 3 is the next free one, so 50 is not probed
      fs::create_directories(dir / "bad");
      std::ofstream(dir / "bad" / "plan_v1.txt") << "EXAMSEAT-PLAN\t1\nSLOT\t2026-12-10 09:00-12:00\nSEAT\tS1\tA\tx\t0\n";
      FilePlanRepository repo((dir / "bad").string());
      bool corrupt = false;
      try { repo.load(1); } catch (const std::runtime_error&) { corrupt = true; }
      CHECK(corrupt); }

    // ---- loading from a folder that does not exist ----
    { FilePlanRepository repo("test_output/does_not_exist");
      CHECK(repo.versions().empty());
      bool threw = false;
      try { repo.load(1); } catch (const std::out_of_range&) { threw = true; }
      CHECK(threw); }

    return finish("test_planner");
}
