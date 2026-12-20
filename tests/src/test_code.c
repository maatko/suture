#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "util.h"

#include <suture/transform.h>
#include <suture/code.h>
#include <suture/stream.h>
#include <suture/tracker.h>

static u4 count_insns(const struct su_insn *insn) {
  u4 count = 0;
  for (; insn != NULL; insn = insn->next)
    count++;
  return count;
}

static struct su_chunk *code_chunk_of(const struct su_method *method) {
  for (u2 i = 0; i < method->attributes_count; i++) {
    if (strcmp(method->attributes[i].name, "Code") == 0)
      return method->attributes[i].chunk;
  }
  return NULL;
}

// parse a method's Code attribute, build it back out, and parse the result
// again; the two parses must describe the same method
static void test_code_round_trip(const u1 *class_bytes, const u4 class_len) {
  u1 *scratch = dup_bytes(class_bytes, class_len);
  CHECK(scratch != NULL);
  if (scratch == NULL)
    return;

  struct su_transform transform = { 0 };
  CHECK_OK(su_transform_init(&transform, scratch, class_len));

  struct su_method *target = find_method(&transform, "dispatch", "(II)I");
  CHECK(target != NULL);

  struct su_chunk *code_chunk = target != NULL ? code_chunk_of(target) : NULL;
  CHECK(code_chunk != NULL);

  if (code_chunk != NULL) {
    struct su_stream input = code_chunk->stream;
    input.cursor = 0;

    struct su_code code = { 0 };
    CHECK_OK(su_code_parse(&code, transform.constant_pool, transform.constant_pool_count, &input));

    // a switch plus a try/catch means instructions, an exception entry, frames
    CHECK(count_insns(code.instructions) > 0);
    CHECK(code.exceptions_count > 0);

    struct su_stream built = { 0 };
    CHECK_OK(su_code_build(&code, &built));
    CHECK(built.length > 0);

    struct su_code reparsed = { 0 };
    built.cursor = 0;
    CHECK_OK(su_code_parse(&reparsed, transform.constant_pool, transform.constant_pool_count, &built));

    CHECK_EQ(count_insns(reparsed.instructions), count_insns(code.instructions));
    CHECK_EQ(reparsed.exceptions_count, code.exceptions_count);
    CHECK_EQ(reparsed.max_stack, code.max_stack);
    CHECK_EQ(reparsed.max_locals, code.max_locals);

    su_code_dispose(&reparsed);
    su_code_dispose(&code);
    free(built.buffer);
  }

  su_transform_dispose(&transform);
  free(scratch);
}

int main(int argc, char **argv) {
  if (argc < 2) {
    printf("usage: %s <path-to-Sample.class>\n", argv[0]);
    return 2;
  }

  u4 class_len = 0;
  u1 *class_bytes = read_file(argv[1], &class_len);
  CHECK(class_bytes != NULL);

  if (class_bytes != NULL) {
    printf("- code_round_trip dispatch (switch + try/catch)\n");
    test_code_round_trip(class_bytes, class_len);

    free(class_bytes);
  }

  CHECK(!print_leaks());
  return TEST_SUMMARY();
}
