#include <stdio.h>
#include <stdlib.h>

#include "test.h"
#include "util.h"

#include <suture/transform.h>
#include <suture/hook.h>
#include <suture/tracker.h>

// init copies class data into its own chunks, so a throwaway copy is enough
static void test_round_trip(const u1 *class_bytes, const u4 class_len) {
  u1 *scratch = dup_bytes(class_bytes, class_len);
  CHECK(scratch != NULL);
  if (scratch == NULL)
    return;

  struct su_transform transform = { 0 };
  CHECK_OK(su_transform_init(&transform, scratch, class_len));

  u1 *rebuilt = NULL;
  u4 rebuilt_len = 0;
  CHECK_OK(su_transform_build(&transform, &rebuilt, &rebuilt_len));

  // with no hooks applied, rebuild must reproduce the class byte-for-byte
  CHECK_EQ(rebuilt_len, class_len);
  if (rebuilt != NULL && rebuilt_len == class_len)
    CHECK_EQ(memcmp(rebuilt, class_bytes, class_len), 0);

  free(rebuilt);
  su_transform_dispose(&transform);
  free(scratch);
}

// apply a tail trampoline to one method, then assert the rebuilt class is still
// structurally valid and carries the generated jump method
static void test_tail(const u1 *class_bytes, const u4 class_len, const char *name, const char *desc) {
  u1 *scratch = dup_bytes(class_bytes, class_len);
  CHECK(scratch != NULL);
  if (scratch == NULL)
    return;

  struct su_transform transform = { 0 };
  CHECK_OK(su_transform_init(&transform, scratch, class_len));

  const u2 original_methods = transform.methods_count;

  struct su_method *target = find_method(&transform, name, desc);
  CHECK(target != NULL);

  if (target != NULL) {
    struct su_hook hook = { 0 };
    hook.type = SU_HOOK_TRAMPOLINE;
    hook.point = SU_HOOK_TAIL;
    hook.name = (char *)name;
    hook.signature = (char *)desc;
    hook.jump = su_hook_jump_name(name);
    hook.jump_signature = su_hook_jump_signature(SU_HOOK_TRAMPOLINE, desc);

    CHECK(hook.jump != NULL);
    CHECK(hook.jump_signature != NULL);

    if (hook.jump != NULL && hook.jump_signature != NULL) {
      CHECK_OK(su_hook_trampoline(&hook, &transform, target));

      u1 *rebuilt = NULL;
      u4 rebuilt_len = 0;
      CHECK_OK(su_transform_build(&transform, &rebuilt, &rebuilt_len));
      CHECK(rebuilt_len > 0);

      if (rebuilt != NULL) {
        struct su_transform verify = { 0 };
        CHECK_OK(su_transform_init(&verify, rebuilt, rebuilt_len));
        CHECK_EQ(verify.methods_count, original_methods + 1);
        su_transform_dispose(&verify);
      }

      free(rebuilt);
    }

    free(hook.jump);
    free(hook.jump_signature);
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
    printf("- round_trip\n");
    test_round_trip(class_bytes, class_len);

    printf("- tail add (static, int return)\n");
    test_tail(class_bytes, class_len, "add", "(II)I");

    printf("- tail greet (instance, void return)\n");
    test_tail(class_bytes, class_len, "greet", "()V");

    printf("- tail mul (instance, long return)\n");
    test_tail(class_bytes, class_len, "mul", "(JJ)J");

    printf("- tail clamp (branches, stack map frames)\n");
    test_tail(class_bytes, class_len, "clamp", "(I)I");

    free(class_bytes);
  }

  CHECK(!print_leaks());
  return TEST_SUMMARY();
}
