#include <stdio.h>
#include <stdlib.h>

#include "test.h"
#include "util.h"

#include <suture/transform.h>
#include <suture/hook.h>
#include <suture/opcodes.h>
#include <suture/stream.h>
#include <suture/tracker.h>

static u2 method_flags(const struct su_method *method) {
  const u1 *header = method->chunk->stream.buffer;
  return (u2)((header[0] << 8) | header[1]);
}

static void test_detour(const u1 *class_bytes, const u4 class_len) {
  u1 *scratch = dup_bytes(class_bytes, class_len);
  CHECK(scratch != NULL);
  if (scratch == NULL)
    return;

  struct su_transform transform = { 0 };
  CHECK_OK(su_transform_init(&transform, scratch, class_len));

  const u2 original_methods = transform.methods_count;

  struct su_method *target = find_method(&transform, "add", "(II)I");
  CHECK(target != NULL);

  if (target != NULL) {
    struct su_hook hook = { 0 };
    hook.type = SU_HOOK_DETOUR;
    hook.point = SU_HOOK_HEAD;
    hook.name = (char *)"add";
    hook.signature = (char *)"(II)I";
    hook.jump = su_hook_jump_name("add");
    hook.jump_signature = su_hook_jump_signature(SU_HOOK_DETOUR, "(II)I");

    CHECK(hook.jump != NULL);
    CHECK(hook.jump_signature != NULL);

    if (hook.jump != NULL && hook.jump_signature != NULL) {
      CHECK_OK(su_hook_detour(&hook, &transform, target));

      u1 *rebuilt = NULL;
      u4 rebuilt_len = 0;
      CHECK_OK(su_transform_build(&transform, &rebuilt, &rebuilt_len));
      CHECK(rebuilt_len > 0);

      if (rebuilt != NULL) {
        struct su_transform verify = { 0 };
        CHECK_OK(su_transform_init(&verify, rebuilt, rebuilt_len));

        // detour adds the relocated original as a private method
        CHECK_EQ(verify.methods_count, original_methods + 1);

        // the target is rewritten so the jvm dispatches straight to native code
        struct su_method *hooked = find_method(&verify, "add", "(II)I");
        CHECK(hooked != NULL);
        if (hooked != NULL)
          CHECK((method_flags(hooked) & ACC_NATIVE) != 0);

        // and the original body now lives under the generated jump name
        CHECK(find_method(&verify, "__suture_jump__add", "(II)I") != NULL);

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
    printf("- detour add (becomes native, body relocated)\n");
    test_detour(class_bytes, class_len);

    free(class_bytes);
  }

  CHECK(!print_leaks());
  return TEST_SUMMARY();
}
