<p align="center">
 <img width="200px" src="logo.png" alt="logo" />
</p>

<p align="center">
  <img src="https://img.shields.io/badge/license-mit-blue.svg" alt="license: mit">
</p>

# suture

a c library for hooking java methods at runtime via jvmti bytecode retransformation.

## how it works

1. **init** — attaches to the running jvm, acquires jvmti retransformation capabilities, and registers a class file load hook.
2. **register** — declares which methods to hook and with what. no bytecode is modified yet.
3. **transform** — triggers class retransformation. the load hook parses each target class, rewrites the relevant methods, and hands the modified bytecode back to the jvm.
4. **dispose** — restores the original class definitions and releases all resources.

## hook types

**detour** — replaces a method entirely. the original body is moved to a generated private method, and the target is marked `native` so it dispatches to your c function. a `jmethodID` to the original is provided so you can still call it.

**trampoline** — injects a call to your c function before the original method body. the original code runs normally after your function returns.

## building

requires a jdk (1.8+) and [meson](https://mesonbuild.com/).

```sh
meson setup build
meson compile -C build
```

## usage

### detour

```c
#include <suture.h>

static jmethodID original;

static void JNICALL hook(JNIEnv *env, jobject self) {
    printf("intercepted\n");
    (*env)->CallVoidMethod(env, self, original);
}

void run() {
    struct su_env env = { 0 };
    su_init(&env);
    su_detour(&env, "com/example/Target", "update", "()V", &original, hook);
    su_transform(&env);

    // ...

    su_dispose(&env);
}
```

### trampoline

```c
static void JNICALL before(JNIEnv *env, jobject self) {
    printf("before update\n");
}

void run() {
    struct su_env env = { 0 };
    su_init(&env);
    su_trampoline(&env, "com/example/Target", "update", "()V", before);
    su_transform(&env);

    // ...

    su_dispose(&env);
}
```

### hooking by method id

if you already have a `jmethodID`, use the `m`-prefixed variants:

```c
su_mdetour(&env, method, &original, hook);
su_mtrampoline(&env, method, before);
```

## api

| function | description |
|---|---|
| `su_init` | attach to the jvm and acquire jvmti capabilities |
| `su_detour` | register a detour hook by class and method name |
| `su_mdetour` | register a detour hook by method id |
| `su_trampoline` | register a trampoline hook by class and method name |
| `su_mtrampoline` | register a trampoline hook by method id |
| `su_transform` | apply all registered hooks |
| `su_dispose` | restore original classes and release resources |

all functions return `enum su_error` (`SU_OK` on success).

## license

[mit](LICENSE)
