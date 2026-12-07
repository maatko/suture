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

enum su_error su_stream_wn(struct su_stream *stream, const u1 *buffer, const u4 size, const u4 offset) {
  if (stream == NULL || buffer == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  if (stream->cursor > stream->length || size > stream->length - stream->cursor || offset > stream->length - stream->cursor - size) {
    const u8 length = (u8)stream->cursor + size + offset;
    if (length > UINT32_MAX)
      return SU_STREAM_TOO_LARGE;

    void *bigger_buffer = realloc(stream->buffer, (size_t)length);

    if (!bigger_buffer)
      return SU_MEMORY_ALLOCATION_FAILURE;

    stream->buffer = (u1 *)bigger_buffer;
    stream->length = (u4)length;
  }

  stream->cursor += offset;
  memcpy(stream->buffer + stream->cursor, buffer, size);
  stream->cursor += size;

  return SU_OK;
}

enum su_error su_stream_w1(struct su_stream *stream, const u1 value, const u4 offset) {
  if (stream == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const u4 type_size = sizeof(u1);
  if (stream->cursor > stream->length || type_size > stream->length - stream->cursor || offset > stream->length - stream->cursor - type_size) {
    const u8 length = (u8)stream->cursor + type_size + offset;
    if (length > UINT32_MAX)
      return SU_STREAM_TOO_LARGE;

    void *bigger_buffer = realloc(stream->buffer, (size_t)length);

    if (!bigger_buffer)
      return SU_MEMORY_ALLOCATION_FAILURE;

    stream->buffer = bigger_buffer;
    stream->length = (u4)length;
  }

  stream->cursor += offset;
  *(stream->buffer + stream->cursor) = value;
  stream->cursor += type_size;

  return SU_OK;
}

enum su_error su_stream_w2(struct su_stream *stream, const u2 value, const u4 offset) {
  if (stream == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const u4 type_size = sizeof(u2);
  if (stream->cursor > stream->length || type_size > stream->length - stream->cursor || offset > stream->length - stream->cursor - type_size) {
    const u8 length = (u8)stream->cursor + type_size + offset;
    if (length > UINT32_MAX)
      return SU_STREAM_TOO_LARGE;

    void *bigger_buffer = realloc(stream->buffer, (size_t)length);

    if (!bigger_buffer)
      return SU_MEMORY_ALLOCATION_FAILURE;

    stream->buffer = bigger_buffer;
    stream->length = (u4)length;
  }

  stream->cursor += offset;
  const u2 swapped_16 = bswap_16(value);
  memcpy(stream->buffer + stream->cursor, &swapped_16, sizeof(u2));
  stream->cursor += type_size;

  return SU_OK;
}

enum su_error su_stream_w4(struct su_stream *stream, const u4 value, const u4 offset) {
  if (stream == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const u4 type_size = sizeof(u4);
  if (stream->cursor > stream->length || type_size > stream->length - stream->cursor || offset > stream->length - stream->cursor - type_size) {
    const u8 length = (u8)stream->cursor + type_size + offset;
    if (length > UINT32_MAX)
      return SU_STREAM_TOO_LARGE;

    void *bigger_buffer = realloc(stream->buffer, (size_t)length);

    if (!bigger_buffer)
      return SU_MEMORY_ALLOCATION_FAILURE;

    stream->buffer = bigger_buffer;
    stream->length = (u4)length;
  }

  stream->cursor += offset;
  const u4 swapped_32 = bswap_32(value);
  memcpy(stream->buffer + stream->cursor, &swapped_32, sizeof(u4));
  stream->cursor += type_size;

  return SU_OK;
}

enum su_error su_stream_w8(struct su_stream *stream, const u8 value, const u4 offset) {
  if (stream == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const u4 type_size = sizeof(u8);
  if (stream->cursor > stream->length || type_size > stream->length - stream->cursor || offset > stream->length - stream->cursor - type_size) {
    const u8 length = (u8)stream->cursor + type_size + offset;
    if (length > UINT32_MAX)
      return SU_STREAM_TOO_LARGE;

    void *bigger_buffer = realloc(stream->buffer, (size_t)length);

    if (!bigger_buffer)
      return SU_MEMORY_ALLOCATION_FAILURE;

    stream->buffer = bigger_buffer;
    stream->length = (u4)length;
  }

  stream->cursor += offset;
  const u8 swapped_64 = bswap_64(value);
  memcpy(stream->buffer + stream->cursor, &swapped_64, sizeof(u8));
  stream->cursor += type_size;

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
    .chunk = 0
  };

  stream->chunk = stream->cursor;

  if (*chunks == NULL) {
    *chunks = chunk;
    if (chunk_out != NULL)
      *chunk_out = chunk;
    return SU_OK;
  }

  struct su_chunk *last_chunk = (*chunks);
  while (last_chunk->next != NULL)
    last_chunk = last_chunk->next;

  chunk->prev = last_chunk;
  last_chunk->next = chunk;

  if (chunk_out != NULL)
    *chunk_out = chunk;

  return SU_OK;
}

enum su_error su_stream_chunk_build(const struct su_chunk *chunks, u1 **buffer, u4 *buffer_size) {
  if (chunks == NULL || buffer == NULL || buffer_size == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  u4 sz = 0;
  u1 *buff = NULL;

  const struct su_chunk *chunk = chunks;
  while (chunk != NULL) {
    const u4 chunk_length = chunk->stream.length;
    if (chunk_length > UINT32_MAX - sz) {
      free(buff);
      return SU_STREAM_TOO_LARGE;
    }

    void *expanded_buff = realloc(buff, (size_t)sz + chunk_length);
    if (expanded_buff == NULL) {
      free(buff);
      return SU_MEMORY_ALLOCATION_FAILURE;
    }

    buff = (u1 *)expanded_buff;
    if (chunk_length > 0)
      memcpy(buff + sz, chunk->stream.buffer, chunk_length);

    sz += chunk_length;
    chunk = chunk->next;
  }

  *buffer = buff;
  *buffer_size = sz;
  return SU_OK;
}