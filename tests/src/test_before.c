#include <stdio.h>

#include "test.h"
#include "util.h"

#include <suture/transform.h>
#include <suture/hook.h>
#include <suture/code.h>
#include <suture/opcodes.h>
#include <suture/stream.h>
#include <suture/tracker.h>

static struct su_chunk *code_chunk_of(const struct su_method *method) {
  for (u2 i = 0; i < method->attributes_count; i++) {
    if (strcmp(method->attributes[i].name, "Code") == 0)
      return method->attributes[i].chunk;
  }
  return NULL;
}

static u4 count_opcode(struct su_transform *transform, struct su_method *method, const u1 opcode) {
  struct su_chunk *code_chunk = code_chunk_of(method);
  if (code_chunk == NULL)
    return 0;

  struct su_stream input = code_chunk->stream;
  input.cursor = 0;

  struct su_code code = { 0 };
  if (su_code_parse(&code, transform->constant_pool, transform->constant_pool_count, &input) != SU_OK)
    return 0;

  u4 count = 0;
  for (struct su_insn *insn = code.instructions; insn != NULL; insn = insn->next) {
    if (insn->opcode == opcode)
      count++;
  }

  su_code_dispose(&code);
  return count;
}

static bool apply_before(const u1 *class_bytes, const u4 class_len, const struct su_hook *hook, u2 *methods_delta, u4 *invokestatic, bool *jump_present) {
  u1 *scratch = dup_bytes(class_bytes, class_len);
  if (scratch == NULL)
    return false;

  bool ok = false;

  struct su_transform transform = { 0 };
  if (su_transform_init(&transform, scratch, class_len) == SU_OK) {
    const u2 before_methods = transform.methods_count;

    struct su_method *target = find_method(&transform, "sum", "(II)I");
    if (target != NULL && su_hook_before(hook, &transform, target) == SU_OK) {
      u1 *rebuilt = NULL;
      u4 rebuilt_len = 0;

      if (su_transform_build(&transform, &rebuilt, &rebuilt_len) == SU_OK && rebuilt != NULL) {
        struct su_transform verify = { 0 };
        if (su_transform_init(&verify, rebuilt, rebuilt_len) == SU_OK) {
          *methods_delta = (u2)(verify.methods_count - before_methods);
          *jump_present = find_method(&verify, "__suture_jump__sum", hook->jump_signature) != NULL;

          struct su_method *rebuilt_sum = find_method(&verify, "sum", "(II)I");
          *invokestatic = rebuilt_sum != NULL ? count_opcode(&verify, rebuilt_sum, INVOKESTATIC) : 0;
          ok = true;

          su_transform_dispose(&verify);
        }
      }

      free(rebuilt);
    }

    su_transform_dispose(&transform);
  }

  free(scratch);
  return ok;
}

static void test_local_all(const u1 *class_bytes, const u4 class_len) {
  struct su_source sources[2] = {
    { SU_SOURCE_LOCAL, 0, "I" },
    { SU_SOURCE_LOCAL, 1, "I" },
  };

  struct su_hook hook = { 0 };
  hook.type = SU_HOOK_BEFORE;
  hook.before_opcode = INVOKESTATIC;
  hook.before_occurrence = SU_MATCH_ALL;
  hook.name = (char *)"sum";
  hook.signature = (char *)"(II)I";
  hook.jump = su_hook_jump_name("sum");
  hook.jump_signature = (char *)"(II)V";
  hook.sources = sources;
  hook.sources_count = 2;

  CHECK(hook.jump != NULL);
  if (hook.jump == NULL)
    return;

  u2 methods_delta = 0;
  u4 invokestatic = 0;
  bool jump_present = false;

  CHECK(apply_before(class_bytes, class_len, &hook, &methods_delta, &invokestatic, &jump_present));
  CHECK_EQ(methods_delta, 1);
  CHECK(jump_present);
  CHECK_EQ(invokestatic, 4);

  free(hook.jump);
}

static void test_capture_first(const u1 *class_bytes, const u4 class_len) {
  struct su_source sources[2] = {
    { SU_SOURCE_ARGUMENT, 0, "I" },
    { SU_SOURCE_ARGUMENT, 1, "I" },
  };

  struct su_hook hook = { 0 };
  hook.type = SU_HOOK_BEFORE;
  hook.before_opcode = INVOKESTATIC;
  hook.before_occurrence = 1;
  hook.name = (char *)"sum";
  hook.signature = (char *)"(II)I";
  hook.jump = su_hook_jump_name("sum");
  hook.jump_signature = (char *)"(II)V";
  hook.sources = sources;
  hook.sources_count = 2;

  CHECK(hook.jump != NULL);
  if (hook.jump == NULL)
    return;

  u2 methods_delta = 0;
  u4 invokestatic = 0;
  bool jump_present = false;

  CHECK(apply_before(class_bytes, class_len, &hook, &methods_delta, &invokestatic, &jump_present));
  CHECK_EQ(methods_delta, 1);
  CHECK(jump_present);
  CHECK_EQ(invokestatic, 3); // two originals + one injected at the first site

  free(hook.jump);
}

static void test_capture_filtered(const u1 *class_bytes, const u4 class_len) {
  struct su_source sources[2] = {
    { SU_SOURCE_ARGUMENT, 0, "I" },
    { SU_SOURCE_ARGUMENT, 1, "I" },
  };

  struct su_hook hook = { 0 };
  hook.type = SU_HOOK_BEFORE;
  hook.before_opcode = INVOKESTATIC;
  hook.before_occurrence = SU_MATCH_ALL;
  hook.before_owner = (char *)"java/lang/Math";
  hook.before_name = (char *)"min";
  hook.before_desc = (char *)"(II)I";
  hook.name = (char *)"sum";
  hook.signature = (char *)"(II)I";
  hook.jump = su_hook_jump_name("sum");
  hook.jump_signature = (char *)"(II)V";
  hook.sources = sources;
  hook.sources_count = 2;

  CHECK(hook.jump != NULL);
  if (hook.jump == NULL)
    return;

  u2 methods_delta = 0;
  u4 invokestatic = 0;
  bool jump_present = false;

  CHECK(apply_before(class_bytes, class_len, &hook, &methods_delta, &invokestatic, &jump_present));
  CHECK_EQ(methods_delta, 1);
  CHECK(jump_present);
  CHECK_EQ(invokestatic, 3);

  free(hook.jump);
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
    printf("- before INVOKESTATIC, all sites, load locals\n");
    test_local_all(class_bytes, class_len);

    printf("- before INVOKESTATIC, occurrence 1, capture args\n");
    test_capture_first(class_bytes, class_len);

    printf("- before INVOKESTATIC, filtered to Math.min, capture args\n");
    test_capture_filtered(class_bytes, class_len);

    free(class_bytes);
  }

  CHECK(!print_leaks());
  return TEST_SUMMARY();
}
