#include "examseat/ConflictChecker.h"

#include <algorithm>

namespace examseat {
namespace {

// The distinct groups (courses) found in one column, in order of first appearance.
std::vector<std::string> groupsInColumn(const Room& room, int c) {
    std::vector<std::string> groups;
    for (int r = 0; r < room.rows(); ++r) {
        const Student* s = room.occupant(r, c);
        if (s != nullptr && std::find(groups.begin(), groups.end(), s->course()) == groups.end())
            groups.push_back(s->course());
    }
    return groups;
}

}  // namespace

std::vector<std::string> findColumnConflicts(const Room& room) {
    std::vector<std::string> problems;
    std::vector<std::string> previous;
    for (int c = 0; c < room.cols(); ++c) {
        std::vector<std::string> now = groupsInColumn(room, c);
        if (now.size() > 1)
            problems.push_back(room.name() + ": column " + std::to_string(c + 1) +
                               " mixes groups " + now[0] + " and " + now[1]);
        for (const std::string& g : now)
            if (std::find(previous.begin(), previous.end(), g) != previous.end())
                problems.push_back(room.name() + ": columns " + std::to_string(c) + " and " +
                                   std::to_string(c + 1) + " both hold group " + g);
        previous = now;
    }
    return problems;
}

std::vector<std::string> findColumnConflicts(const ExamSession& session) {
    std::vector<std::string> all;
    for (const auto& room : session.rooms()) {
        std::vector<std::string> p = findColumnConflicts(*room);
        all.insert(all.end(), p.begin(), p.end());
    }
    return all;
}

}  // namespace examseat
