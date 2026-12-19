set(TICKET_FREETYPE_ROOT "${CMAKE_CURRENT_LIST_DIR}")

set(TICKET_FREETYPE_SOURCES
    "${TICKET_FREETYPE_ROOT}/upstream/src/base/ftbase.c"
    "${TICKET_FREETYPE_ROOT}/upstream/src/base/ftbbox.c"
    "${TICKET_FREETYPE_ROOT}/upstream/src/base/ftbitmap.c"
    "${TICKET_FREETYPE_ROOT}/upstream/src/base/ftdebug.c"
    "${TICKET_FREETYPE_ROOT}/upstream/src/base/ftfstype.c"
    "${TICKET_FREETYPE_ROOT}/upstream/src/base/ftgasp.c"
    "${TICKET_FREETYPE_ROOT}/upstream/src/base/ftglyph.c"
    "${TICKET_FREETYPE_ROOT}/upstream/src/base/ftinit.c"
    "${TICKET_FREETYPE_ROOT}/upstream/src/base/ftmm.c"
    "${TICKET_FREETYPE_ROOT}/upstream/src/sfnt/sfnt.c"
    "${TICKET_FREETYPE_ROOT}/upstream/src/truetype/truetype.c"
    "${TICKET_FREETYPE_ROOT}/upstream/src/smooth/smooth.c"
    "${TICKET_FREETYPE_ROOT}/port/freetype_system.c"
)

set(TICKET_FREETYPE_INCLUDE_DIRS
    "${TICKET_FREETYPE_ROOT}/upstream/include"
    "${TICKET_FREETYPE_ROOT}/port"
)

set(TICKET_FREETYPE_COMPILE_DEFINITIONS
    FT2_BUILD_LIBRARY
    "FT_CONFIG_MODULES_H=<freetype_modules.h>"
    "FT_CONFIG_OPTIONS_H=<freetype_options.h>"
)
