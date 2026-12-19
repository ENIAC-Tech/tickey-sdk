#include <ft2build.h>

#include FT_CONFIG_CONFIG_H
#include <freetype/internal/ftdebug.h>
#include <freetype/internal/ftstream.h>
#include <freetype/ftsystem.h>
#include <freetype/fterrors.h>
#include <freetype/fttypes.h>

#include <stdio.h>
#include <stdlib.h>

FT_CALLBACK_DEF(void*)
ft_alloc(FT_Memory memory, long size) {
  FT_UNUSED(memory);
  return malloc((size_t)size);
}

FT_CALLBACK_DEF(void*)
ft_realloc(FT_Memory memory, long cur_size, long new_size, void* block) {
  FT_UNUSED(memory);
  FT_UNUSED(cur_size);
  return realloc(block, (size_t)new_size);
}

FT_CALLBACK_DEF(void)
ft_free(FT_Memory memory, void* block) {
  FT_UNUSED(memory);
  free(block);
}

#ifndef FT_CONFIG_OPTION_DISABLE_STREAM_SUPPORT

#undef FT_COMPONENT
#define FT_COMPONENT trace_io

#define STREAM_FILE(stream) ((FILE*)stream->descriptor.pointer)

FT_CALLBACK_DEF(void)
ft_stdio_stream_close(FT_Stream stream) {
  fclose(STREAM_FILE(stream));

  stream->descriptor.pointer = NULL;
  stream->size = 0;
  stream->base = 0;
}

FT_CALLBACK_DEF(unsigned long)
ft_stdio_stream_io(FT_Stream stream,
                   unsigned long offset,
                   unsigned char* buffer,
                   unsigned long count) {
  FILE* file = STREAM_FILE(stream);

  if (!count && offset > stream->size) {
    return 1;
  }

  if (stream->pos != offset) {
    fseek(file, (long)offset, SEEK_SET);
  }

  return (unsigned long)fread(buffer, 1, count, file);
}

FT_BASE_DEF(FT_Error)
FT_Stream_Open(FT_Stream stream, const char* filepathname) {
  FILE* file;

  if (!stream) {
    return FT_THROW(Invalid_Stream_Handle);
  }

  stream->descriptor.pointer = NULL;
  stream->pathname.pointer = (char*)filepathname;
  stream->base = 0;
  stream->pos = 0;
  stream->read = NULL;
  stream->close = NULL;

  file = fopen(filepathname, "rb");
  if (!file) {
    return FT_THROW(Cannot_Open_Resource);
  }

  fseek(file, 0, SEEK_END);
  stream->size = (unsigned long)ftell(file);
  if (!stream->size) {
    fclose(file);
    return FT_THROW(Cannot_Open_Stream);
  }
  fseek(file, 0, SEEK_SET);

  stream->descriptor.pointer = file;
  stream->read = ft_stdio_stream_io;
  stream->close = ft_stdio_stream_close;

  return FT_Err_Ok;
}

#endif

#ifdef FT_DEBUG_MEMORY
extern FT_Int ft_mem_debug_init(FT_Memory memory);
extern void ft_mem_debug_done(FT_Memory memory);
#endif

FT_BASE_DEF(FT_Memory)
FT_New_Memory(void) {
  FT_Memory memory = (FT_Memory)malloc(sizeof(*memory));
  if (memory) {
    memory->user = 0;
    memory->alloc = ft_alloc;
    memory->realloc = ft_realloc;
    memory->free = ft_free;
#ifdef FT_DEBUG_MEMORY
    ft_mem_debug_init(memory);
#endif
  }
  return memory;
}

FT_BASE_DEF(void)
FT_Done_Memory(FT_Memory memory) {
#ifdef FT_DEBUG_MEMORY
  ft_mem_debug_done(memory);
#endif
  free(memory);
}
