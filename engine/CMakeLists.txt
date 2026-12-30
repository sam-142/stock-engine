cmake_minimum_required(VERSION 3.24)
project(stock_engine LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(engine src/size_speeds.cpp src/simulator.cpp src/engine_files.cpp)
target_include_directories(engine PUBLIC src)
target_compile_options(engine PRIVATE -Wall -Wextra -Wpedantic -Werror)

add_executable(stock_engine src/main.cpp)
target_link_libraries(stock_engine PRIVATE engine)

include(FetchContent)
FetchContent_Declare(Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG v3.9.1
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(Catch2)

add_executable(engine_tests tests/size_speeds_test.cpp tests/simulator_test.cpp)
target_link_libraries(engine_tests PRIVATE engine Catch2::Catch2WithMain)

enable_testing()
add_test(NAME engine_tests COMMAND engine_tests)
