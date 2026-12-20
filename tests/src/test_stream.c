#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test.h"

#include <suture/stream.h>
#include <suture/tracker.h>

static void test_write_read_primitives(void) {
  struct su_stream s = { 0 };

  CHECK_OK(su_stream_w1(&s, 0x12, 0));
  CHECK_OK(su_stream_w2(&s, 0x3456, 0));
  CHECK_OK(su_stream_w4(&s, 0x789ABCDE, 0));

  CHECK_EQ(s.length, 7);
  CHECK(s.capacity >= s.length);

  CHECK_EQ(s.buffer[0], 0x12);
  CHECK_EQ(s.buffer[1], 0x34);
  CHECK_EQ(s.buffer[2], 0x56);
  CHECK_EQ(s.buffer[3], 0x78);
  CHECK_EQ(s.buffer[4], 0x9A);
  CHECK_EQ(s.buffer[5], 0xBC);
  CHECK_EQ(s.buffer[6], 0xDE);

  s.cursor = 0;

  u1 a;
  u2 b;
  u4 c;
  CHECK_OK(su_stream_r1(&s, &a, 0));
  CHECK_OK(su_stream_r2(&s, &b, 0));
  CHECK_OK(su_stream_r4(&s, &c, 0));

  CHECK_EQ(a, 0x12);
  CHECK_EQ(b, 0x3456);
  CHECK_EQ(c, 0x789ABCDE);

  free(s.buffer);
}

static void test_read_past_end(void) {
  struct su_stream s = { 0 };
  CHECK_OK(su_stream_w2(&s, 0xAABB, 0));

  s.cursor = 0;

  u4 v;
  CHECK_EQ(su_stream_r4(&s, &v, 0), SU_STREAM_AT_END);

  free(s.buffer);
}

static void test_growth(void) {
  struct su_stream s = { 0 };

  for (u4 i = 0; i < 1000; i++)
    CHECK_OK(su_stream_w1(&s, (u1)(i & 0xFF), 0));

  CHECK_EQ(s.length, 1000);
  CHECK(s.capacity >= 1000);

  s.cursor = 0;
  for (u4 i = 0; i < 1000; i++) {
    u1 v;
    CHECK_OK(su_stream_r1(&s, &v, 0));
    CHECK_EQ(v, (u1)(i & 0xFF));
  }

  free(s.buffer);
}

static void free_chunks(struct su_chunk *chunk) {
  while (chunk != NULL) {
    struct su_chunk *next = chunk->next;
    free(chunk->stream.buffer);
    free(chunk);
    chunk = next;
  }
}

static void test_chunk_build(void) {
  struct su_stream s = { 0 };
  struct su_chunk *chunks = NULL;

  CHECK_OK(su_stream_w4(&s, 0xDEADBEEF, 0));
  CHECK_OK(su_stream_chunk(&s, &chunks, NULL));

  CHECK_OK(su_stream_w4(&s, 0x0BADF00D, 0));
  CHECK_OK(su_stream_chunk(&s, &chunks, NULL));

  u1 *out = NULL;
  u4 out_len = 0;
  CHECK_OK(su_stream_chunk_build(chunks, &out, &out_len));

  CHECK_EQ(out_len, s.length);
  if (out != NULL && out_len == s.length)
    CHECK_EQ(memcmp(out, s.buffer, out_len), 0);

  free(out);
  free_chunks(chunks);
  free(s.buffer);
}

int main(void) {
  RUN(test_write_read_primitives);
  RUN(test_read_past_end);
  RUN(test_growth);
  RUN(test_chunk_build);

  CHECK(!print_leaks());
  return TEST_SUMMARY();
}
