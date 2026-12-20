#ifndef SUTURE_H
#define SUTURE_H

#include <suture/error.h>
#include <suture/hook.h>
#include <suture/types.h>

#include <jni.h>
#include <jvmti.h>

#include <stdbool.h>

struct su_env {
  enum su_error error;

  JavaVM *jvm;
  jvmtiEnv *jvmti;

  struct su_class *classes;
  u2 classes_count;

  bool allow_redefinition;

  // when non-NULL, each transformed class is written to this directory as
  // <dotted-class-name>.class; set it after su_init and before su_transform
  const char *dump_directory;
};

#ifdef __cplusplus
extern "C" {
#endif

enum su_error su_init(struct su_env *env);

enum su_error su_detour(struct su_env *env, const char *class_name, const char *method_name, const char *method_signature, jmethodID *original_method, void *function);

enum su_error su_mdetour(struct su_env *env, jmethodID method, jmethodID *original_method, void *function);

enum su_error su_trampoline(struct su_env *env, const char *class_name, const char *method_name, const char *method_signature, enum su_hook_point point, void *function);

enum su_error su_mtrampoline(struct su_env *env, jmethodID method, enum su_hook_point point, void *function);

enum su_error su_before(struct su_env *env, const char *class_name, const char *method_name, const char *method_signature, const struct su_site *site, const struct su_source *sources, u2 sources_count, void *function);

enum su_error su_transform(struct su_env *env);

enum su_error su_dispose(struct su_env *env);

#ifdef __cplusplus
}
#endif

#endif // SUTURE_H