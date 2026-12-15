#include "examseat/FilePlanRepository.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>

#include "examseat/StringUtil.h"

namespace examseat {
namespace {

std::vector<std::string> splitTabs(const std::string& line) {
    std::vector<std::string> parts;
    std::string current;
    for (char ch : line) {
        if (ch == '\t') { parts.push_back(current); current.clear(); }
        else current += ch;
    }
    parts.push_back(current);
    return parts;
}

bool toWholeNumber(const std::string& s, int& out) {
    if (s.empty() || s.size() > 6) return false;
    int v = 0;
    for (char ch : s) {
        if (ch < '0' || ch > '9') return false;
        v = v * 10 + (ch - '0');
    }
    out = v;
    return true;
}

void checkField(const std::string& value) {
    if (value.find('\t') != std::string::npos || value.find('\n') != std::string::npos ||
        value.find('\r') != std::string::npos)
        throw std::runtime_error("cannot save: '" + value + "' contains a tab or line break");
}

}  // namespace

FilePlanRepository::FilePlanRepository(std::string folder) : folder_(std::move(folder)) {}

std::string FilePlanRepository::pathFor(int version) const {
    return folder_ + "/plan_v" + std::to_string(version) + ".txt";
}

std::vector<int> FilePlanRepository::versions() const {
    std::vector<int> found;
    for (int v = 1;; ++v) {
        std::ifstream probe(pathFor(v));
        if (!probe) break;
        found.push_back(v);
    }
    return found;
}

int FilePlanRepository::save(const SeatingPlan& plan) {
    for (const SeatAssignment& a : plan.seats()) { checkField(a.studentId); checkField(a.roomName); }
    for (const DutyAssignment& d : plan.duties()) { checkField(d.invigilatorId); checkField(d.roomName); }

    std::error_code ec;
    std::filesystem::create_directories(folder_, ec);
    if (ec) throw std::runtime_error("cannot create folder '" + folder_ + "': " + ec.message());

    const int version = static_cast<int>(versions().size()) + 1;
    const std::string finalPath = pathFor(version);
    const std::string tempPath = finalPath + ".tmp";
    {
        std::ofstream out(tempPath);
        if (!out) throw std::runtime_error("cannot write '" + tempPath + "'");
        out << "EXAMSEAT-PLAN\t1\n";
        out << "SLOT\t" << plan.slot().toString() << "\n";
        for (const SeatAssignment& a : plan.seats())
            out << "SEAT\t" << a.studentId << "\t" << a.roomName << "\t" << a.row << "\t" << a.col << "\n";
        for (const DutyAssignment& d : plan.duties())
            out << "DUTY\t" << d.invigilatorId << "\t" << d.roomName << "\n";
        out.flush();
        if (!out) throw std::runtime_error("writing '" + tempPath + "' failed");
    }
    std::filesystem::rename(tempPath, finalPath, ec);   // the plan appears only when complete
    if (ec) {
        std::filesystem::remove(tempPath, ec);
        throw std::runtime_error("cannot finish saving '" + finalPath + "'");
    }
    return version;
}

SeatingPlan FilePlanRepository::load(int version) const {
    const std::string path = pathFor(version);
    std::ifstream in(path);
    if (version < 1 || !in) throw std::out_of_range("no saved plan with version " + std::to_string(version));

    auto bad = [&](int lineNo, const std::string& why) {
        return std::runtime_error(path + " line " + std::to_string(lineNo) + ": " + why);
    };

    std::string line;
    int lineNo = 0;
    if (!std::getline(in, line) || trim(line) != "EXAMSEAT-PLAN\t1")
        throw bad(1, "not an ExamSeat plan file");
    ++lineNo;
    if (!std::getline(in, line)) throw bad(2, "missing SLOT line");
    ++lineNo;
    std::vector<std::string> head = splitTabs(trim(line));
    if (head.size() != 2 || head[0] != "SLOT") throw bad(lineNo, "expected 'SLOT<TAB>date time'");
    TimeSlot slot("2000-01-01", 0, 1);
    try {
        slot = TimeSlot::parse(head[1]);
    } catch (const std::invalid_argument& e) {
        throw bad(lineNo, e.what());
    }

    SeatingPlan plan(slot);
    while (std::getline(in, line)) {
        ++lineNo;
        line = trim(line);
        if (line.empty()) continue;
        std::vector<std::string> f = splitTabs(line);
        if (f[0] == "SEAT") {
            int row = 0, col = 0;
            if (f.size() != 5 || !toWholeNumber(f[3], row) || !toWholeNumber(f[4], col))
                throw bad(lineNo, "bad SEAT line");
            if (!plan.addSeat(f[1], f[2], row, col)) throw bad(lineNo, "duplicate or invalid seat");
        } else if (f[0] == "DUTY") {
            if (f.size() != 3) throw bad(lineNo, "bad DUTY line");
            if (!plan.addDuty(f[1], f[2])) throw bad(lineNo, "duplicate or invalid duty");
        } else {
            throw bad(lineNo, "unknown line type '" + f[0] + "'");
        }
    }
    return plan;
}

}  // namespace examseat
