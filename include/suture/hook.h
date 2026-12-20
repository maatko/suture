#ifndef SUTURE_HOOK_H
#define SUTURE_HOOK_H

#include "disasm.h"
#include "error.h"

#include <jni.h>

// occurrence sentinel: inject before every matching instruction, not just one
#define SU_MATCH_ALL ((u2)0)

struct su_transform;
struct su_method;

enum su_hook_type {
  SU_HOOK_DETOUR,
  SU_HOOK_TRAMPOLINE,
  SU_HOOK_BEFORE
};

enum su_hook_point {
  SU_HOOK_HEAD,
  SU_HOOK_TAIL
};

enum su_hook_place {
  SU_PLACE_BEFORE,
  SU_PLACE_AFTER,
  SU_PLACE_REPLACE
};

enum su_source_kind {
  SU_SOURCE_LOCAL,
  SU_SOURCE_ARGUMENT
};

struct su_source {
  enum su_source_kind kind;

  u2 index;
  const char *descriptor;
};

struct su_site {
  u1 opcode;

  // optional callee filter for invoke instructions; NULL fields match anything
  const char *owner;
  const char *name;
  const char *descriptor;

  // SU_MATCH_ALL, or the 1-based position among the matches to inject before
  u2 occurrence;

  // whether to run before, after, or in place of the matched instruction
  enum su_hook_place place;
};

struct su_hook {
  enum su_hook_type type;
  enum su_hook_point point;

  char *name;
  char *signature;

  char *jump;
  char *jump_signature;

  jmethodID *native;
  void *function;

  u1 before_opcode;
  char *before_owner;
  char *before_name;
  char *before_desc;
  u2 before_occurrence;
  enum su_hook_place before_place;

  struct su_source *sources;
  u2 sources_count;
};

#ifdef __cplusplus
extern "C" {
#endif

enum su_error su_hook_detour(const struct su_hook *hook, struct su_transform *transform, struct su_method *method);

enum su_error su_hook_trampoline(const struct su_hook *hook, struct su_transform *transform, struct su_method *method);

enum su_error su_hook_before(const struct su_hook *hook, struct su_transform *transform, struct su_method *method);

char *su_hook_jump_name(const char *name);

char *su_hook_jump_signature(enum su_hook_type type, const char *signature);

#ifdef __cplusplus
}
#endif

#endif // SUTURE_HOOK_H