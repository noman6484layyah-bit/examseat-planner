// ExamSeat console application (checkpoint 25%).
//   Module 1: load and validate the CSV data      (menu 1)
//   Module 2: generate a seating plan             (menu 2) + chart, lookup, rule check
//   Persistence: plans are saved to plans/plan_vN.txt and can be loaded in a later run (menu 6)
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

#include "examseat/ConflictChecker.h"
#include "examseat/DataLoader.h"
#include "examseat/ExamSession.h"
#include "examseat/FilePlanRepository.h"
#include "examseat/SeatingPlanner.h"
#include "examseat/StringUtil.h"

using namespace examseat;

namespace {

const char* kDefaultFolder = "data/sample";
const char* kDefaultSlot = "2026-12-10 09:00-12:00";
const char* kPlansFolder = "plans";
const char* kOutputFolder = "output";

struct AppState {
    std::unique_ptr<ExamSession> session;   // data loaded by menu 1
    std::unique_ptr<SeatingPlan> plan;      // generated (menu 2) or loaded (menu 6)
    bool planIsFresh = false;               // true only for a plan generated in this run
};

// Reads one line. Returns false when the input ends (so piped input stops cleanly).
bool readLine(const std::string& prompt, std::string& out) {
    std::cout << prompt << std::flush;
    if (!std::getline(std::cin, out)) return false;
    out = trim(out);
    return true;
}

// Asks until the user types a whole number from lo to hi. `defaultValue` < 0 means no default.
bool askNumber(const std::string& prompt, int lo, int hi, int defaultValue, int& result) {
    for (;;) {
        std::string text;
        if (!readLine(prompt, text)) return false;
        if (text.empty() && defaultValue >= 0) { result = defaultValue; return true; }
        bool digits = !text.empty() && text.size() <= 6 &&
                      std::all_of(text.begin(), text.end(), [](char ch) { return ch >= '0' && ch <= '9'; });
        if (digits) {
            int v = std::stoi(text);
            if (v >= lo && v <= hi) { result = v; return true; }
        }
        std::cout << "  Please enter a whole number from " << lo << " to " << hi << ".\n";
    }
}

// ---- chart printing (works from a SeatingPlan, so it also works for a plan loaded from file) ----
std::vector<std::string> roomsInPlan(const SeatingPlan& plan) {
    std::vector<std::string> names;
    for (const SeatAssignment& a : plan.seats())
        if (std::find(names.begin(), names.end(), a.roomName) == names.end()) names.push_back(a.roomName);
    return names;
}

void printChart(std::ostream& out, const SeatingPlan& plan, const std::string& roomName, const ExamSession* session) {
    int rows = 0, cols = 0;
    if (session != nullptr)
        for (const auto& r : session->rooms())
            if (r->name() == roomName) { rows = r->rows(); cols = r->cols(); }
    std::vector<SeatAssignment> seats = plan.seatsInRoom(roomName);
    for (const SeatAssignment& a : seats) { rows = std::max(rows, a.row + 1); cols = std::max(cols, a.col + 1); }
    if (rows == 0 || cols == 0) { out << roomName << ": no students seated\n"; return; }

    std::size_t width = 1;
    for (const SeatAssignment& a : seats) width = std::max(width, a.studentId.size());
    std::vector<std::vector<std::string>> grid(static_cast<std::size_t>(rows),
                                               std::vector<std::string>(static_cast<std::size_t>(cols), "."));
    std::vector<std::string> columnGroup(static_cast<std::size_t>(cols), "");
    for (const SeatAssignment& a : seats) {
        grid[static_cast<std::size_t>(a.row)][static_cast<std::size_t>(a.col)] = a.studentId;
        if (session != nullptr) {
            const Student* s = session->findStudent(a.studentId);
            if (s != nullptr) columnGroup[static_cast<std::size_t>(a.col)] = s->course();
        }
    }
    auto cell = [&](const std::string& text) {
        std::string t = text;
        t.resize(std::max(width, std::size_t(6)), ' ');
        return t;
    };
    out << "Room " << roomName << "  (" << rows << " rows x " << cols << " columns, "
        << seats.size() << " students)  slot " << plan.slot().toString() << "\n";
    out << "  col:";
    for (int c = 0; c < cols; ++c) out << " " << cell(std::to_string(c + 1));
    out << "\n";
    if (session != nullptr) {
        out << "  grp:";
        for (int c = 0; c < cols; ++c) out << " " << cell(columnGroup[static_cast<std::size_t>(c)].empty() ? "-" : columnGroup[static_cast<std::size_t>(c)]);
        out << "\n";
    }
    for (int r = 0; r < rows; ++r) {
        out << "  " << (r + 1 < 10 ? " " : "") << (r + 1) << ": ";
        for (int c = 0; c < cols; ++c) out << " " << cell(grid[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)]);
        out << "\n";
    }
}

// ---- menu actions ----
void doLoad(AppState& state) {
    std::string folder, slotText;
    if (!readLine(std::string("Data folder [") + kDefaultFolder + "]: ", folder)) return;
    if (folder.empty()) folder = kDefaultFolder;

    TimeSlot slot = TimeSlot::parse(kDefaultSlot);
    for (;;) {
        if (!readLine(std::string("Exam slot YYYY-MM-DD HH:MM-HH:MM [") + kDefaultSlot + "]: ", slotText)) return;
        if (slotText.empty()) slotText = kDefaultSlot;
        try { slot = TimeSlot::parse(slotText); break; }
        catch (const std::invalid_argument& e) { std::cout << "  " << e.what() << "\n"; }
    }

    auto session = std::make_unique<ExamSession>(slot);
    LoadReport report = loadSession(folder, *session);
    std::string rejectedPath = std::string(kOutputFolder) + "/rejected_rows.txt";
    bool written = writeRejectedRows(report, rejectedPath);

    for (const std::string& e : report.fatalErrors) std::cout << "  ERROR: " << e << "\n";
    std::cout << "Loaded " << report.students << " students, " << report.rooms << " rooms, "
              << report.invigilators << " invigilators. Rejected rows: " << report.rejected.size() << "\n";
    for (std::size_t i = 0; i < report.rejected.size() && i < 5; ++i) std::cout << "  rejected: " << report.rejected[i] << "\n";
    if (report.rejected.size() > 5) std::cout << "  ... see the full list in " << rejectedPath << "\n";
    else if (written && !report.rejected.empty()) std::cout << "  (saved to " << rejectedPath << ")\n";

    if (!report.ok()) { std::cout << "Data not loaded: fix the errors above and try again.\n"; return; }
    if (report.students == 0) std::cout << "Note: there are no students to seat.\n";
    state.session = std::move(session);
    state.plan.reset();
    state.planIsFresh = false;
}

void doGenerate(AppState& state) {
    if (!state.session) { std::cout << "Load data first (menu 1).\n"; return; }
    if (state.session->students().empty()) { std::cout << "There are no students to seat.\n"; return; }
    if (state.session->rooms().empty()) { std::cout << "There are no rooms to seat students in.\n"; return; }

    ColumnPlanner planner;
    const SeatingPlanner& rule = planner;     // the menu only knows the abstract class
    PlanResult result = rule.generate(*state.session);

    int total = static_cast<int>(state.session->students().size());
    std::cout << rule.name() << ": seated " << result.plan.seats().size() << " of " << total
              << " students in " << result.roomsUsed << " room(s).\n";
    std::cout << "  spacer columns: " << result.spacerColumns
              << ", empty seats left at the end of group columns: " << result.emptySeatsInUsedColumns << "\n";
    if (!result.unseated.empty()) {
        std::cout << "  NOT SEATED (" << result.unseated.size() << "): not enough room under the column rule. First ones:";
        for (std::size_t i = 0; i < result.unseated.size() && i < 8; ++i) std::cout << " " << result.unseated[i];
        std::cout << "\n";
    }
    std::vector<std::string> problems = findColumnConflicts(*state.session);
    std::cout << "  Rule check: " << (problems.empty() ? "PASSED" : "FAILED") << "\n";
    for (const std::string& p : problems) std::cout << "    " << p << "\n";

    state.plan = std::make_unique<SeatingPlan>(result.plan);
    state.planIsFresh = true;
    try {
        FilePlanRepository repo(kPlansFolder);
        int version = repo.save(*state.plan);
        std::cout << "  Saved as " << kPlansFolder << "/plan_v" << version << ".txt\n";
    } catch (const std::exception& e) {
        std::cout << "  WARNING: the plan could not be saved: " << e.what() << "\n";
    }
}

void doChart(AppState& state) {
    if (!state.plan) { std::cout << "No plan yet: generate one (menu 2) or load one (menu 6).\n"; return; }
    std::vector<std::string> names = roomsInPlan(*state.plan);
    std::cout << "Rooms with students:";
    for (const std::string& n : names) std::cout << " " << n;
    std::cout << "\n";
    std::string typed;
    if (!readLine("Room name: ", typed)) return;
    for (const std::string& n : names)
        if (toUpper(n) == toUpper(typed)) { printChart(std::cout, *state.plan, n, state.session.get()); return; }
    std::cout << "  '" << typed << "' is not one of the rooms above.\n";
}

void doLookup(AppState& state) {
    if (!state.plan) { std::cout << "No plan yet: generate one (menu 2) or load one (menu 6).\n"; return; }
    std::string roll;
    if (!readLine("Roll number: ", roll)) return;
    if (roll.empty()) { std::cout << "  Please type a roll number.\n"; return; }
    const SeatAssignment* a = state.plan->findStudent(toUpper(roll));
    if (a == nullptr) { std::cout << "  " << toUpper(roll) << " has no seat in this plan.\n"; return; }
    std::cout << "  " << a->studentId;
    if (state.session) {
        const Student* s = state.session->findStudent(a->studentId);
        if (s != nullptr) std::cout << " (" << s->name() << ", " << s->course() << ")";
    }
    std::cout << ": room " << a->roomName << ", row " << (a->row + 1) << ", column " << (a->col + 1)
              << ", slot " << state.plan->slot().toString() << "\n";
}

void doCheck(AppState& state) {
    if (!state.session || !state.plan || !state.planIsFresh) {
        std::cout << "The rule check needs a plan generated in this run (menu 2).\n";
        return;
    }
    std::vector<std::string> problems = findColumnConflicts(*state.session);
    std::cout << "Rule check: " << (problems.empty() ? "PASSED, every column has one group and neighbouring columns differ."
                                                    : "FAILED") << "\n";
    for (const std::string& p : problems) std::cout << "  " << p << "\n";
}

void doLoadPlan(AppState& state) {
    FilePlanRepository repo(kPlansFolder);
    std::vector<int> versions = repo.versions();
    if (versions.empty()) { std::cout << "No saved plans in '" << kPlansFolder << "' yet. Generate one first (menu 2).\n"; return; }
    std::cout << "Saved versions: 1 to " << versions.back() << "\n";
    int version = 0;
    if (!askNumber("Version to load [" + std::to_string(versions.back()) + "]: ", 1, versions.back(), versions.back(), version)) return;
    try {
        SeatingPlan loaded = repo.load(version);
        state.plan = std::make_unique<SeatingPlan>(loaded);
        state.planIsFresh = false;
        std::cout << "Loaded version " << version << ": " << loaded.seats().size() << " seats, slot "
                  << loaded.slot().toString() << ", rooms: " << roomsInPlan(loaded).size() << "\n";
    } catch (const std::exception& e) {
        std::cout << "  Could not load the plan: " << e.what() << "\n";
    }
}

void doExport(AppState& state) {
    if (!state.plan) { std::cout << "No plan yet: generate one (menu 2) or load one (menu 6).\n"; return; }
    std::error_code ec;
    std::filesystem::create_directories(kOutputFolder, ec);
    std::string path = std::string(kOutputFolder) + "/seating_charts.txt";
    std::ofstream out(path);
    if (!out) { std::cout << "  Cannot write " << path << "\n"; return; }
    for (const std::string& room : roomsInPlan(*state.plan)) {
        printChart(out, *state.plan, room, state.session.get());
        out << "\n";
    }
    std::cout << "Charts for " << roomsInPlan(*state.plan).size() << " rooms written to " << path << "\n";
}

void printMenu() {
    std::cout << "\n=== ExamSeat ===\n"
              << " 1. Load data (students, rooms, invigilators)\n"
              << " 2. Generate seating plan and save it\n"
              << " 3. Show a room's seating chart\n"
              << " 4. Find a student's seat\n"
              << " 5. Check the plan against the column rule\n"
              << " 6. Load a saved plan from file\n"
              << " 7. Export all seating charts to a file\n"
              << " 0. Exit\n";
}

}  // namespace

int main() {
    AppState state;
    for (;;) {
        printMenu();
        int choice = 0;
        if (!askNumber("Choice: ", 0, 7, -1, choice)) break;      // input ended
        if (choice == 0) break;
        switch (choice) {
            case 1: doLoad(state); break;
            case 2: doGenerate(state); break;
            case 3: doChart(state); break;
            case 4: doLookup(state); break;
            case 5: doCheck(state); break;
            case 6: doLoadPlan(state); break;
            case 7: doExport(state); break;
        }
    }
    std::cout << "Goodbye.\n";
    return 0;
}
