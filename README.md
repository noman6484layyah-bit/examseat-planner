# ExamSeat: Exam Seating and Invigilation Planner

A C++ program that builds exam seating plans and assigns invigilators automatically.
Rule (SEECS column rule): each column holds one group, and neighbouring columns hold different groups.
If no valid plan exists, it explains why instead of crashing.

> Status: **25% checkpoint (Assignment 3).** Working: data loading and validation, column-rule seating, rule checker, plan files saved and reloaded. Next: invigilator assignment, admin login, OS-style room allocation.

## Build and run

Requires: a C++17 compiler (g++), CMake 3.16+, Python 3 (for test data only).

```bash
# Windows (MSYS2 g++ with Ninja):
cmake -S . -B build -G Ninja
# Windows with make instead:  cmake -S . -B build -G "MinGW Makefiles"
# Linux / macOS:              cmake -S . -B build

cmake --build build
ctest --test-dir build --output-on-failure     # run the tests
./build/console_app/examseat                   # Windows: build\console_app\examseat.exe
```

## Generate test data

```bash
python tools/generate_data.py --edge      # writes data/generated/ (normal sets + edge cases)
```

Each of the 16 folders in `data/generated/edge/` has an `EXPECTED.txt` saying what the program must do.

## Project layout

| Folder | What it holds |
|---|---|
| `core/` | All logic as a library: classes, placement, checking. No keyboard or screen code. |
| `console_app/` | The console menu that calls `core`. |
| `tests/` | Automated tests (`ctest`). |
| `tools/` | Test-data generator. |
| `docs/` | `SPEC.md`: file formats and rules. Read it before writing code. |
| `data/sample/` | Synthetic sample dataset (188 students, 5 rooms, 10 invigilators). No real student data. |
| `test_data/edge/` | 16 edge-case folders, each with an `EXPECTED.txt`. |
| `plans/` | Saved seating plans (`plan_v1.txt`, ...), written and read back by the program. |
| `output/` | `rejected_rows.txt` and `seating_charts.txt` written by the program. |
| `test_evidence/` | Saved output of the tests and of the two-run persistence demo. |

## Team workflow

- Never commit directly to `main`. Make a branch (`feature/placement-engine`), open a pull request, and have one teammate review it.
- Commit small and often, from your own GitHub account.
- Run `ctest` before every pull request. A red test blocks the merge.
- Never commit passwords, `.env` files or real student data.

## Team

| Member | Area |
|---|---|
| Noman Ahmad (514634) | OOP design, storage layer, integration and review |
| Muhammad Sulaiman Ali (595239) | To be agreed |
| [Third member] | To be agreed |
