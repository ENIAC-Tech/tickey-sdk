# SPDX-License-Identifier: LicenseRef-TICKEY-SDK
cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED TICKEY_SDK_PATH)
    set(TICKEY_SDK_PATH "${CMAKE_CURRENT_LIST_DIR}/../tickey-sdk")
    if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/../../cmake/project.cmake")
        set(TICKEY_SDK_PATH "${CMAKE_CURRENT_LIST_DIR}/../..")
    endif()
endif()

get_filename_component(TICKEY_SDK_PATH "${TICKEY_SDK_PATH}" ABSOLUTE
                       BASE_DIR "${CMAKE_CURRENT_LIST_DIR}")
if(NOT EXISTS "${TICKEY_SDK_PATH}/src/Tickey.h")
    message(FATAL_ERROR "Place tickey-sdk next to starter or set -DTICKEY_SDK_PATH=/path/to/tickey-sdk")
endif()
list(APPEND EXTRA_COMPONENT_DIRS "${TICKEY_SDK_PATH}")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(tickey_starter VERSION 0.1.0)
