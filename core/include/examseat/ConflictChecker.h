#pragma once
#include <string>
#include <vector>

#include "examseat/ExamSession.h"
#include "examseat/Room.h"

namespace examseat {

// Independent check of the SEECS column rule on a finished room grid:
//   1. every column holds students of ONE group (course), and
//   2. two neighbouring columns never hold the same group.
// Students sitting one behind the other in a column is normal and is not reported.
// Returns one readable message per problem. An empty list means the room is valid.
std::vector<std::string> findColumnConflicts(const Room& room);

std::vector<std::string> findColumnConflicts(const ExamSession& session);   // all rooms

}  // namespace examseat
