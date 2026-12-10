#include <suture/stream.h>

#include "internal.h"

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#  define bswap_16(x) (x)
#  define bswap_32(x) (x)
#  define bswap_64(x) (x)
#elif defined(__clang__) || (defined(__GNUC__) && (__GNUC__ > 4 || (__GNUC__ == 4 && __GNUC_MINOR__ >= 3)))
#  define bswap_16(x) __builtin_bswap16(x)
#  define bswap_32(x) __builtin_bswap32(x)
#  define bswap_64(x) __builtin_bswap64(x)
#elif defined(_MSC_VER)
#  include <stdlib.h>
#  define bswap_16(x) _byteswap_ushort(x)
#  define bswap_32(x) _byteswap_ulong(x)
#  define bswap_64(x) _byteswap_uint64(x)
#elif defined(__APPLE__)
#  include <libkern/OSByteOrder.h>
#  define bswap_16(x) OSSwapInt16(x)
#  define bswap_32(x) OSSwapInt32(x)
#  define bswap_64(x) OSSwapInt64(x)
#else
#  include <byteswap.h>
#endif

enum su_error su_stream_rn(struct su_stream *stream, u1 *buffer, const u4 size, const u4 offset) {
  if (stream == NULL || buffer == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  if (stream->cursor > stream->length ||
      offset > stream->length - stream->cursor ||
      size > stream->length - stream->cursor - offset)
    return SU_STREAM_AT_END;

  stream->cursor += offset;
  memcpy(buffer, stream->buffer + stream->cursor, size);
  stream->cursor += size;

  return SU_OK;
}

enum su_error su_stream_r1(struct su_stream *stream, u1 *value, const u4 offset) {
  if (stream == NULL || value == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const u4 type_size = sizeof(u1);
  if (stream->cursor > stream->length ||
      type_size > stream->length - stream->cursor ||
      offset > stream->length - stream->cursor - type_size)
    return SU_STREAM_AT_END;

  stream->cursor += offset;
  *value = stream->buffer[stream->cursor];

  stream->cursor += type_size;
  return SU_OK;
}

enum su_error su_stream_r2(struct su_stream *stream, u2 *value, const u4 offset) {
  if (stream == NULL || value == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const u4 type_size = sizeof(u2);
  if (stream->cursor > stream->length ||
      type_size > stream->length - stream->cursor ||
      offset > stream->length - stream->cursor - type_size)
    return SU_STREAM_AT_END;

  stream->cursor += offset;

  u2 intern;
  memcpy(&intern, stream->buffer + stream->cursor, sizeof(u2));
  (*value) = bswap_16(intern);

  stream->cursor += type_size;
  return SU_OK;
}

enum su_error su_stream_r4(struct su_stream *stream, u4 *value, const u4 offset) {
  if (stream == NULL || value == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const u4 type_size = sizeof(u4);
  if (stream->cursor > stream->length ||
      type_size > stream->length - stream->cursor ||
      offset > stream->length - stream->cursor - type_size)
    return SU_STREAM_AT_END;

  stream->cursor += offset;

  u4 intern;
  memcpy(&intern, stream->buffer + stream->cursor, sizeof(u4));
  (*value) = bswap_32(intern);

  stream->cursor += type_size;
  return SU_OK;
}

enum su_error su_stream_r8(struct su_stream *stream, u8 *value, const u4 offset) {
  if (stream == NULL || value == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const u4 type_size = sizeof(u8);
  if (stream->cursor > stream->length ||
      type_size > stream->length - stream->cursor ||
      offset > stream->length - stream->cursor - type_size)
    return SU_STREAM_AT_END;

  stream->cursor += offset;

  u8 intern;
  memcpy(&intern, stream->buffer + stream->cursor, sizeof(u8));
  (*value) = bswap_64(intern);

  stream->cursor += type_size;
  return SU_OK;
}

static enum su_error su_stream_ensure(struct su_stream *stream, const u8 needed) {
  if (needed > UINT32_MAX)
    return SU_STREAM_TOO_LARGE;

  if ((u4)needed > stream->capacity) {
    u4 new_cap = stream->capacity;
    if (new_cap == 0)
      new_cap = stream->length > 0 ? stream->length : 64;

    while (new_cap < (u4)needed) {
      if (new_cap > UINT32_MAX / 2) {
        new_cap = (u4)needed;
        break;
      }
      new_cap *= 2;
    }

    void *bigger = realloc(stream->buffer, (size_t)new_cap);
    if (!bigger)
      return SU_MEMORY_ALLOCATION_FAILURE;

    stream->buffer = (u1 *)bigger;
    stream->capacity = new_cap;
  }

  if ((u4)needed > stream->length)
    stream->length = (u4)needed;

  return SU_OK;
}

enum su_error su_stream_wn(struct su_stream *stream, const u1 *buffer, const u4 size, const u4 offset) {
  if (stream == NULL || buffer == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const u8 needed = (u8)stream->cursor + size + offset;
  if (needed > stream->length) {
    const enum su_error status = su_stream_ensure(stream, needed);
    if (status != SU_OK) return status;
  }

  stream->cursor += offset;
  memcpy(stream->buffer + stream->cursor, buffer, size);
  stream->cursor += size;

  return SU_OK;
}

enum su_error su_stream_w1(struct su_stream *stream, const u1 value, const u4 offset) {
  if (stream == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const u8 needed = (u8)stream->cursor + sizeof(u1) + offset;
  if (needed > stream->length) {
    const enum su_error status = su_stream_ensure(stream, needed);
    if (status != SU_OK) return status;
  }

  stream->cursor += offset;
  *(stream->buffer + stream->cursor) = value;
  stream->cursor += sizeof(u1);

  return SU_OK;
}

enum su_error su_stream_w2(struct su_stream *stream, const u2 value, const u4 offset) {
  if (stream == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const u8 needed = (u8)stream->cursor + sizeof(u2) + offset;
  if (needed > stream->length) {
    const enum su_error status = su_stream_ensure(stream, needed);
    if (status != SU_OK) return status;
  }

  stream->cursor += offset;
  const u2 swapped_16 = bswap_16(value);
  memcpy(stream->buffer + stream->cursor, &swapped_16, sizeof(u2));
  stream->cursor += sizeof(u2);

  return SU_OK;
}

enum su_error su_stream_w4(struct su_stream *stream, const u4 value, const u4 offset) {
  if (stream == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const u8 needed = (u8)stream->cursor + sizeof(u4) + offset;
  if (needed > stream->length) {
    const enum su_error status = su_stream_ensure(stream, needed);
    if (status != SU_OK) return status;
  }

  stream->cursor += offset;
  const u4 swapped_32 = bswap_32(value);
  memcpy(stream->buffer + stream->cursor, &swapped_32, sizeof(u4));
  stream->cursor += sizeof(u4);

  return SU_OK;
}

enum su_error su_stream_w8(struct su_stream *stream, const u8 value, const u4 offset) {
  if (stream == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const u8 needed = (u8)stream->cursor + sizeof(u8) + offset;
  if (needed > stream->length) {
    const enum su_error status = su_stream_ensure(stream, needed);
    if (status != SU_OK) return status;
  }

  stream->cursor += offset;
  const u8 swapped_64 = bswap_64(value);
  memcpy(stream->buffer + stream->cursor, &swapped_64, sizeof(u8));
  stream->cursor += sizeof(u8);

  return SU_OK;
}

enum su_error su_stream_chunk(struct su_stream *stream, struct su_chunk **chunks, struct su_chunk **chunk_out) {
  if (stream == NULL || chunks == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  if (stream->cursor < stream->chunk)
    return SU_STREAM_INVALID_CHUNK;

  const u4 chunk_size = stream->cursor - stream->chunk;

  u1 *buffer = NULL;
  if (chunk_size > 0) {
    buffer = (u1 *)malloc(sizeof(u1) * chunk_size);
    if (buffer == NULL)
      return SU_MEMORY_ALLOCATION_FAILURE;
    memcpy(buffer, stream->buffer + stream->chunk, chunk_size);
  }

  struct su_chunk *chunk = malloc(sizeof(struct su_chunk));
  if (chunk == NULL) {
    free(buffer);
    return SU_MEMORY_ALLOCATION_FAILURE;
  }

  chunk->next = NULL;
  chunk->prev = NULL;

  chunk->stream = (struct su_stream){
    .buffer = buffer,
    .length = chunk_size,
    .cursor = chunk_size,
    .chunk = 0,
    .capacity = chunk_size
  };

  stream->chunk = stream->cursor;

  if (*chunks == NULL) {
    chunk->prev = chunk;
    *chunks = chunk;
    if (chunk_out != NULL)
      *chunk_out = chunk;
    return SU_OK;
  }

  struct su_chunk *last_chunk = (*chunks)->prev;

  chunk->prev = last_chunk;
  last_chunk->next = chunk;
  (*chunks)->prev = chunk;

  if (chunk_out != NULL)
    *chunk_out = chunk;

  return SU_OK;
}

enum su_error su_stream_chunk_build(const struct su_chunk *chunks, u1 **buffer, u4 *buffer_size) {
  if (chunks == NULL || buffer == NULL || buffer_size == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  u4 total = 0;
  for (const struct su_chunk *chunk = chunks; chunk != NULL; chunk = chunk->next) {
    if (chunk->stream.length > UINT32_MAX - total)
      return SU_STREAM_TOO_LARGE;
    total += chunk->stream.length;
  }

  if (total == 0) {
    *buffer = NULL;
    *buffer_size = 0;
    return SU_OK;
  }

  u1 *buff = (u1 *)malloc((size_t)total);
  if (buff == NULL)
    return SU_MEMORY_ALLOCATION_FAILURE;

  u4 offset = 0;
  for (const struct su_chunk *chunk = chunks; chunk != NULL; chunk = chunk->next) {
    if (chunk->stream.length > 0)
      memcpy(buff + offset, chunk->stream.buffer, chunk->stream.length);
    offset += chunk->stream.length;
  }

  *buffer = buff;
  *buffer_size = total;
  return SU_OK;
}