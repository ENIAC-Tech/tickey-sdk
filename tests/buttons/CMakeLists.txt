add_executable(tickey_buttons probe.cpp ../../src/Buttons.cpp)
target_compile_features(tickey_buttons PRIVATE cxx_std_17)
target_include_directories(tickey_buttons PRIVATE fakes ../../src)
add_test(NAME button_transitions COMMAND tickey_buttons)
