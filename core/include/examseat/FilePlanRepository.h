#pragma once
#include <string>
#include <vector>

#include "examseat/PlanRepository.h"

namespace examseat {

// PERSISTENCE: stores every plan as a text file  <folder>/plan_v1.txt, plan_v2.txt, ...
// Old versions are never overwritten. A new file is written to a temporary name first and
// renamed only when it is complete, so a crash cannot leave a half-written plan behind.
//
// File format (fields separated by TAB):
//   EXAMSEAT-PLAN  1
//   SLOT           2026-12-10 09:00-12:00
//   SEAT           <roll no>  <room>  <row>  <col>     (0-based)
//   DUTY           <invigilator id>  <room>
class FilePlanRepository : public PlanRepository {
public:
    explicit FilePlanRepository(std::string folder);

    int save(const SeatingPlan& plan) override;           // throws std::runtime_error on failure
    SeatingPlan load(int version) const override;         // std::out_of_range / std::runtime_error
    std::vector<int> versions() const override;

private:
    std::string pathFor(int version) const;
    std::string folder_;
};

}  // namespace examseat
