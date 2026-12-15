#pragma once
#include <string>
#include <vector>

#include "examseat/ExamSession.h"
#include "examseat/SeatingPlan.h"

namespace examseat {

struct PlanResult {
    explicit PlanResult(TimeSlot slot) : plan(std::move(slot)) {}
    SeatingPlan plan;
    std::vector<std::string> unseated;   // roll numbers that did not fit anywhere
    int roomsUsed = 0;
    int spacerColumns = 0;               // empty columns left between two columns of one group
    int emptySeatsInUsedColumns = 0;     // wasted seats at the end of a group's last column
};

// Abstract planner: the menu only knows this class, so another rule can be added later.
class SeatingPlanner {
public:
    virtual ~SeatingPlanner() = default;
    virtual std::string name() const = 0;
    // Places the students of the session into its rooms and returns the plan.
    virtual PlanResult generate(ExamSession& session) const = 0;
};

// MODULE 2: the SEECS column rule.
//  - Students are grouped by `course` (for example CS-14, EE-14).
//  - One column holds one group, filled top to bottom in roll-number order.
//  - Neighbouring columns hold different groups. If only one group is left, an empty
//    "spacer" column is left between its columns.
//  - Bigger rooms are filled first, so fewer rooms are needed.
class ColumnPlanner : public SeatingPlanner {
public:
    std::string name() const override { return "Column planner"; }
    PlanResult generate(ExamSession& session) const override;
};

}  // namespace examseat
