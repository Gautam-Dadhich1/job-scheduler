cmake_minimum_required(VERSION 3.16)
project(job_scheduler CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()
find_package(GTest REQUIRED)
add_executable(unit_tests tests/test_task.cpp)
target_include_directories(unit_tests PRIVATE src)
target_link_libraries(unit_tests GTest::gtest_main)
add_test(NAME unit COMMAND unit_tests)

find_package(Threads REQUIRED)
set(PG_HINTS /opt/homebrew/opt/postgresql@17 /opt/homebrew/opt/libpq)
find_path(PQ_INCLUDE libpq-fe.h HINTS ${PG_HINTS}
    PATH_SUFFIXES include/postgresql@17 include/postgresql include REQUIRED)
find_library(PQ_LIB pq HINTS ${PG_HINTS} PATH_SUFFIXES lib/postgresql lib REQUIRED)

add_executable(scheduler src/main.cpp)
target_include_directories(scheduler PRIVATE ${PQ_INCLUDE})
target_link_libraries(scheduler ${PQ_LIB} Threads::Threads)
