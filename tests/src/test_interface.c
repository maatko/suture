#include <stdio.h>
#include <stdlib.h>

#include "test.h"
#include "util.h"

#include <suture/transform.h>
#include <suture/hook.h>
#include <suture/opcodes.h>
#include <suture/tracker.h>

// hooking any method on an interface must be refused
static void test_interface_rejected(const u1 *class_bytes, const u4 class_len) {
  u1 *scratch = dup_bytes(class_bytes, class_len);
  CHECK(scratch != NULL);
  if (scratch == NULL)
    return;

  struct su_transform transform = { 0 };
  CHECK_OK(su_transform_init(&transform, scratch, class_len));

  CHECK((transform.access_flags & ACC_INTERFACE) != 0);

  struct su_method *target = find_method(&transform, "ping", "()V");
  CHECK(target != NULL);

  if (target != NULL) {
    struct su_hook hook = { 0 };
    hook.type = SU_HOOK_TRAMPOLINE;
    hook.point = SU_HOOK_HEAD;
    hook.name = (char *)"ping";
    hook.signature = (char *)"()V";
    hook.jump = su_hook_jump_name("ping");
    hook.jump_signature = su_hook_jump_signature(SU_HOOK_TRAMPOLINE, "()V");

    if (hook.jump != NULL && hook.jump_signature != NULL) {
      CHECK_EQ(su_hook_trampoline(&hook, &transform, target), SU_DETOUR_INVALID_TARGET);
      CHECK_EQ(su_hook_detour(&hook, &transform, target), SU_DETOUR_INVALID_TARGET);
    }

    free(hook.jump);
    free(hook.jump_signature);
  }

  su_transform_dispose(&transform);
  free(scratch);
}

int main(int argc, char **argv) {
  if (argc < 2) {
    printf("usage: %s <path-to-Service.class>\n", argv[0]);
    return 2;
  }

  u4 class_len = 0;
  u1 *class_bytes = read_file(argv[1], &class_len);
  CHECK(class_bytes != NULL);

  if (class_bytes != NULL) {
    printf("- interface_rejected\n");
    test_interface_rejected(class_bytes, class_len);

    free(class_bytes);
  }

  CHECK(!print_leaks());
  return TEST_SUMMARY();
}
