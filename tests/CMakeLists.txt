add_executable(test_core test_core.cpp)
target_link_libraries(test_core PRIVATE examseat_core)
add_test(NAME core COMMAND test_core)

add_executable(test_contracts test_contracts.cpp)
target_link_libraries(test_contracts PRIVATE examseat_core)
add_test(NAME contracts COMMAND test_contracts)

# These two tests read data/sample and test_data/edge, so they run from the project root.
add_executable(test_reader test_reader.cpp)
target_link_libraries(test_reader PRIVATE examseat_core)
add_test(NAME reader COMMAND test_reader WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

add_executable(test_planner test_planner.cpp)
target_link_libraries(test_planner PRIVATE examseat_core)
add_test(NAME planner COMMAND test_planner WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
