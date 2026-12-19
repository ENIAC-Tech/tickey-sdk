#ifndef TICKET_FREETYPE_OPTIONS_H_
#define TICKET_FREETYPE_OPTIONS_H_

#include <freetype/config/ftoption.h>

/*
 * The upstream smooth rasterizer puts FT_RENDER_POOL_SIZE bytes in a local
 * array.  Its desktop default is 16 KiB, which is larger than several ESP
 * render-task stacks before accounting for any caller frames.  The rasterizer
 * already handles a smaller pool by splitting complex outlines into bands, so
 * keep the same antialiased output without carrying the desktop stack cost.
 */
#undef FT_RENDER_POOL_SIZE
#define FT_RENDER_POOL_SIZE 4096L

/* Keep the shared runtime independent of optional codecs and shapers. */
#undef FT_CONFIG_OPTION_USE_LZW
#undef FT_CONFIG_OPTION_USE_ZLIB
#undef FT_CONFIG_OPTION_USE_BZIP2
#undef FT_CONFIG_OPTION_USE_PNG
#undef FT_CONFIG_OPTION_USE_HARFBUZZ
#undef FT_CONFIG_OPTION_USE_HARFBUZZ_DYNAMIC
#undef FT_CONFIG_OPTION_USE_BROTLI

#endif
