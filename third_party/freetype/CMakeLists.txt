include("${CMAKE_CURRENT_LIST_DIR}/sources.cmake")

idf_component_register(
    SRCS ${TICKET_FREETYPE_SOURCES}
    INCLUDE_DIRS ${TICKET_FREETYPE_INCLUDE_DIRS}
)

target_compile_definitions(
    ${COMPONENT_LIB}
    PRIVATE ${TICKET_FREETYPE_COMPILE_DEFINITIONS}
)
