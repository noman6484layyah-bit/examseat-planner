#include "examseat/SeatingPlanner.h"

#include <algorithm>

namespace examseat {
namespace {

struct Group {
    std::string name;
    std::vector<const Student*> members;   // sorted by roll number
    std::size_t next = 0;                  // first member not yet seated
    std::size_t left() const { return members.size() - next; }
};

bool anyLeft(const std::vector<Group>& groups) {
    for (const Group& g : groups)
        if (g.left() > 0) return true;
    return false;
}

// The group with the most students left that is not `avoid`. -1 if there is none.
// Taking the biggest first keeps a large group from being stranded at the end.
int pickGroup(const std::vector<Group>& groups, int avoid) {
    int best = -1;
    for (int i = 0; i < static_cast<int>(groups.size()); ++i) {
        if (i == avoid || groups[static_cast<std::size_t>(i)].left() == 0) continue;
        if (best < 0 || groups[static_cast<std::size_t>(i)].left() > groups[static_cast<std::size_t>(best)].left())
            best = i;
    }
    return best;
}

}  // namespace

PlanResult ColumnPlanner::generate(ExamSession& session) const {
    PlanResult result(session.slot());

    // 1. Group the students by course. Sorting makes the result the same on every run.
    std::vector<Group> groups;
    for (const auto& s : session.students()) {
        auto it = std::find_if(groups.begin(), groups.end(),
                               [&](const Group& g) { return g.name == s->course(); });
        if (it == groups.end()) {
            groups.push_back(Group());
            groups.back().name = s->course();
            it = groups.end() - 1;
        }
        it->members.push_back(s.get());
    }
    std::sort(groups.begin(), groups.end(), [](const Group& a, const Group& b) { return a.name < b.name; });
    for (Group& g : groups)
        std::sort(g.members.begin(), g.members.end(),
                  [](const Student* a, const Student* b) { return a->id() < b->id(); });

    // 2. Biggest rooms first (stable, so equal rooms keep the order of the file).
    std::vector<Room*> order;
    for (auto& room : session.rooms()) {
        room->clearAllSeats();
        order.push_back(room.get());
    }
    std::stable_sort(order.begin(), order.end(),
                     [](const Room* a, const Room* b) { return a->capacity() > b->capacity(); });

    // 3. Fill each room column by column.
    for (Room* room : order) {
        if (!anyLeft(groups)) break;
        int previous = -1;                 // group of the column just filled, -1 = none
        bool used = false;
        for (int c = 0; c < room->cols() && anyLeft(groups); ++c) {
            int available = 0;
            for (int r = 0; r < room->rows(); ++r)
                if (room->isAvailable(r, c)) ++available;
            if (available == 0) { previous = -1; continue; }   // fully broken column acts as a spacer

            int g = pickGroup(groups, previous);
            if (g < 0) {                   // only the previous group is left: leave a spacer column
                ++result.spacerColumns;
                previous = -1;
                continue;
            }
            Group& group = groups[static_cast<std::size_t>(g)];
            int filled = 0;
            for (int r = 0; r < room->rows() && group.left() > 0; ++r) {
                if (!room->isFree(r, c)) continue;
                const Student* s = group.members[group.next++];
                room->place(*s, r, c);
                result.plan.addSeat(s->id(), room->name(), r, c);
                ++filled;
            }
            result.emptySeatsInUsedColumns += available - filled;
            previous = g;
            used = true;
        }
        if (used) ++result.roomsUsed;
    }

    // 4. Anyone left did not fit: report them instead of hiding it.
    for (const Group& g : groups)
        for (std::size_t i = g.next; i < g.members.size(); ++i) result.unseated.push_back(g.members[i]->id());
    return result;
}

}  // namespace examseat
