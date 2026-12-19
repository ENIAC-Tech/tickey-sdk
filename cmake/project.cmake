# Include before ESP-IDF's project.cmake in a source checkout.
get_filename_component(TICKEY_SDK_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
list(APPEND EXTRA_COMPONENT_DIRS "${TICKEY_SDK_ROOT}")
