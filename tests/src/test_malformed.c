#include <stdio.h>
#include <stdlib.h>

#include "test.h"

#include <suture/transform.h>
#include <suture/tracker.h>

static void test_null_and_empty(void) {
  struct su_transform transform = { 0 };
  u1 dummy = 0;

  CHECK_EQ(su_transform_init(&transform, NULL, 4), SU_MISSING_REQUIRED_PARAMETERS);
  CHECK_EQ(su_transform_init(&transform, &dummy, 0), SU_MISSING_REQUIRED_PARAMETERS);

  su_transform_dispose(&transform);
}

static void test_bad_magic(void) {
  u1 bytes[] = { 0xDE, 0xAD, 0xBE, 0xEF, 0x00, 0x00, 0x00, 0x34 };

  struct su_transform transform = { 0 };
  CHECK_EQ(su_transform_init(&transform, bytes, sizeof(bytes)), SU_JVM_INVALID_CLASS_MAGIC);
  su_transform_dispose(&transform);
}

// valid magic and version, but the stream ends before the constant pool count
static void test_truncated_header(void) {
  u1 bytes[] = { 0xCA, 0xFE, 0xBA, 0xBE, 0x00, 0x00, 0x00, 0x34 };

  struct su_transform transform = { 0 };
  CHECK(su_transform_init(&transform, bytes, sizeof(bytes)) != SU_OK);
  su_transform_dispose(&transform);
}

// constant pool claims entries that are not present in the stream
static void test_truncated_constant_pool(void) {
  u1 bytes[] = { 0xCA, 0xFE, 0xBA, 0xBE, 0x00, 0x00, 0x00, 0x34, 0x00, 0x05 };

  struct su_transform transform = { 0 };
  CHECK(su_transform_init(&transform, bytes, sizeof(bytes)) != SU_OK);
  su_transform_dispose(&transform);
}

int main(void) {
  RUN(test_null_and_empty);
  RUN(test_bad_magic);
  RUN(test_truncated_header);
  RUN(test_truncated_constant_pool);

  CHECK(!print_leaks());
  return TEST_SUMMARY();
}
