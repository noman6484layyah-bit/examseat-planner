@echo off
REM Builds ExamSeat and its tests with plain g++ (no CMake needed). Run from this folder.
set SRC=core/src/StringUtil.cpp core/src/TimeSlot.cpp core/src/Person.cpp core/src/Student.cpp core/src/Invigilator.cpp core/src/Room.cpp core/src/ExamSession.cpp core/src/SeatingPlan.cpp core/src/SeatingStrategy.cpp core/src/PlanRepository.cpp core/src/CsvReader.cpp core/src/DataLoader.cpp core/src/ConflictChecker.cpp core/src/SeatingPlanner.cpp core/src/FilePlanRepository.cpp
g++ -std=c++17 -Wall -Wextra -Icore/include %SRC% console_app/main.cpp -o examseat.exe || goto :err
g++ -std=c++17 -Wall -Wextra -Icore/include %SRC% tests/test_reader.cpp -o test_reader.exe || goto :err
g++ -std=c++17 -Wall -Wextra -Icore/include %SRC% tests/test_planner.cpp -o test_planner.exe || goto :err
echo Build OK. Run examseat.exe, test_reader.exe, test_planner.exe
goto :eof
:err
echo BUILD FAILED
