cmake_minimum_required(VERSION 3.16)
project(tickey_host_tests LANGUAGES CXX)
enable_testing()

add_subdirectory(buttons)
add_subdirectory(storage)

add_executable(tickey_policy policy.cpp ../src/ui/SpectraPalette.cpp)
target_compile_features(tickey_policy PRIVATE cxx_std_17)
target_include_directories(tickey_policy PRIVATE ../src)
add_test(NAME battery_and_palette COMMAND tickey_policy)
