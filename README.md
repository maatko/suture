<p align="center">
 <img width="200px" src="logo.png" alt="logo" />
</p>

<p align="center">
  <img src="https://img.shields.io/badge/license-mit-blue.svg" alt="license: mit">
</p>

# suture

a c library for hooking java methods at runtime via jvmti bytecode retransformation.

## how it works

suture hooks java methods by rewriting class bytecode at runtime through jvmti's class retransformation mechanism. the library never touches the original class files on disk — all modifications happen in memory when the jvm loads or reloads a class.

the lifecycle follows four steps:

1. **init** — attaches to the running jvm, acquires jvmti retransformation capabilities, and installs a `ClassFileLoadHook` callback that intercepts class loading.
2. **register** — records which methods to hook and how. nothing is modified yet — hooks are queued until transform is called.
3. **transform** — requests the jvm to retransform the target classes. as each class is reloaded, the hook callback receives its raw bytecode, parses the class file structure (constant pool, methods, attributes, code), applies the registered hooks, and returns the modified bytecode to the jvm.
4. **dispose** — redefines all modified classes back to their original bytecode, unregisters the callback, relinquishes jvmti capabilities, and frees all allocated resources.

### hook types

**detour** — fully replaces a method. the original body is relocated to a generated private method (prefixed `__suture_jump__`), and the target is rewritten as `native` so it dispatches directly to your c function. a `jmethodID` to the relocated original is provided, allowing you to call through to it.

**trampoline** — injects a native call at a chosen point in a method without replacing it. the library generates a private `native` method with the same parameter signature, inserts the argument loads and an invoke into the original method's bytecode, and adjusts the stack and code attributes accordingly. the insertion point is `SU_HOOK_HEAD` (before the first instruction, so your function runs on entry) or `SU_HOOK_TAIL` (before the method's last return instruction, so your function runs just before it exits).

## building

requires a jdk (1.8+) and [meson](https://mesonbuild.com/).

```sh
meson setup build
meson compile -C build
```

to build with visual studio, use the visual studio backend and open the generated solution:

```sh
meson setup build --backend=vs
meson compile -C build
```

alternatively, open a [developer command prompt](https://learn.microsoft.com/en-us/visualstudio/ide/reference/command-prompt-powershell) and use the default ninja backend — it will pick up msvc automatically:

```sh
meson setup build
meson compile -C build
```

## testing

the test suite lives in `tests/` and is driven by meson. it exercises the pure bytecode core (streams, disassembly, assembly, code attributes, transforms and hooks), so it needs no running jvm — only `javac`, which compiles the sample classes in `tests/samples/` at build time.

```sh
meson test -C build
```

add `--print-errorlogs -v` to see the output of individual cases:

```sh
meson test -C build --print-errorlogs -v
```

the suites cover stream read/write and growth, class round-tripping, detour and trampoline hooks (including the `HEAD`/`TAIL` insertion points), a parse/build round-trip of a method with a switch and a try/catch, interface rejection, and malformed input handling.

tests are never run as part of a compile — only `meson test` runs them. the leak check in each suite is active only when the memory tracker is compiled in (that is, when `NDEBUG` is not defined); the functional assertions run regardless of build type.

## usage

all api functions return `enum su_error`. return values should always be checked — silently ignoring errors can leave the jvm in a partially hooked state that is difficult to diagnose.

### detour

intercept a method and optionally forward to the original:

```c
#include <suture.h>

static jmethodID original;

static void JNICALL on_attack(JNIEnv *env, jobject self) {
    printf("attack intercepted\n");

    // forward to the original method
    (*env)->CallVoidMethod(env, self, original);
}

enum su_error setup(struct su_env *env) {
    enum su_error status = SU_OK;

    status = su_init(env);
    if (status != SU_OK)
        return status;

    status = su_detour(env, "net/minecraft/client/Minecraft", "startAttack", "()V", &original, on_attack);
    if (status != SU_OK)
        goto cleanup;

    status = su_transform(env);
    if (status != SU_OK)
        goto cleanup;

    return SU_OK;

cleanup:
    su_dispose(env);
    return status;
}
```

### trampoline

run code at a chosen point in a method without replacing it. the insertion point is one of:

- `SU_HOOK_HEAD` — before the first instruction, so your function runs on entry.
- `SU_HOOK_TAIL` — before the method's last return instruction, so your function runs just before it exits.

```c
static void JNICALL before_attack(JNIEnv *env, jobject self) {
    printf("attack is about to fire\n");
}

enum su_error setup(struct su_env *env) {
    enum su_error status = SU_OK;

    status = su_init(env);
    if (status != SU_OK)
        return status;

    status = su_trampoline(env, "net/minecraft/client/Minecraft", "startAttack", "()V", SU_HOOK_HEAD, before_attack);
    if (status != SU_OK)
        goto cleanup;

    status = su_transform(env);
    if (status != SU_OK)
        goto cleanup;

    return SU_OK;

cleanup:
    su_dispose(env);
    return status;
}
```

### before

run native code before matching instructions inside a method. a `struct su_site` says *where* to fire (the constants live in `<suture/opcodes.h>`):

- `opcode` — the instruction to match.
- `owner` / `name` / `descriptor` — an optional callee filter for invokes; leave a field `NULL` to match anything. a filter only matches invoke instructions.
- `occurrence` — `SU_MATCH_ALL` (the default) to fire before every match, or the 1-based position among the matches to pick a single site when the method has several identical calls.
- `place` — where the native call goes relative to the matched instruction:
  - `SU_PLACE_BEFORE` (the default) — run the native, then the instruction. argument capture works here.
  - `SU_PLACE_AFTER` — run the instruction, then the native. local sources only; an invoke's arguments are already consumed, so `SU_SOURCE_ARGUMENT` is rejected — use `SU_PLACE_BEFORE` to see a call's arguments.
  - `SU_PLACE_REPLACE` — drop the instruction and run the native in its place. supported for void invoke instructions only, so the operand stack stays balanced; both source kinds work.

what your native receives is an ordered list of argument sources. each source is either a method local or an argument of the matched call, with its jvm type descriptor:

- `SU_SOURCE_LOCAL` — `index` is the local slot.
- `SU_SOURCE_ARGUMENT` — `index` is the 0-based argument of the matched invoke. suture spills the call's operands into scratch locals, hands your native the ones you asked for, then restores them so the original call runs untouched.

```c
#include <suture/opcodes.h>

// the native is static and void; its parameters are derived from the sources,
// so capturing a String argument gives `(JNIEnv *, jclass, jstring)`
static void JNICALL before_send(JNIEnv *env, jclass owner, jstring message) {
    // inspect the message about to be logged
}

enum su_error setup(struct su_env *env) {
    enum su_error status = SU_OK;

    status = su_init(env);
    if (status != SU_OK)
        return status;

    struct su_site site = {
        .opcode = INVOKEVIRTUAL,
        .owner = "java/io/PrintStream",
        .name = "println",
        .descriptor = "(Ljava/lang/String;)V",
        .occurrence = SU_MATCH_ALL,
    };

    struct su_source sources[] = {
        { SU_SOURCE_ARGUMENT, 0, "Ljava/lang/String;" }, // the println argument
    };

    status = su_before(env, "net/minecraft/client/Minecraft", "tick", "(I)V", &site, sources, 1, before_send);
    if (status != SU_OK)
        goto cleanup;

    status = su_transform(env);
    if (status != SU_OK)
        goto cleanup;

    return SU_OK;

cleanup:
    su_dispose(env);
    return status;
}
```

the type descriptor picks the load (`I`/`J`/`F`/`D` or a reference like `Ljava/lang/String;`) and the matching parameter in the derived descriptor, which always returns `void`; for an argument source it must match the called method's real parameter type. the instruction is matched in its canonical form, so loads such as `iload_1` match when you pass `ILOAD`. argument capture needs a fall-through path into the matched instruction, which ordinary call sites have.

### hooking by method id

if you already have a `jmethodID`, use the `m`-prefixed variants:

```c
su_mdetour(&env, method, &original, hook);
su_mtrampoline(&env, method, SU_HOOK_HEAD, before);
```

### dumping transformed classes

to inspect what suture produced, set `dump_directory` on the env after `su_init`
and before `su_transform`. every transformed class is written there as
`<dotted-class-name>.class` (e.g. `net.minecraft.client.Minecraft.class`), ready
to open in a decompiler or `javap`. leave it `NULL` (the default) to disable.

```c
status = su_init(&env);
// ...register hooks...
env.dump_directory = "C:\\suture_dumps"; // the directory must already exist
status = su_transform(&env);
```

## api

| function | description |
|---|---|
| `su_init` | attach to the jvm and acquire jvmti capabilities |
| `su_detour` | register a detour hook by class and method name |
| `su_mdetour` | register a detour hook by method id |
| `su_trampoline` | register a trampoline hook by class and method name |
| `su_mtrampoline` | register a trampoline hook by method id |
| `su_before` | register a hook that runs before matching instructions, by class and method name |
| `su_transform` | apply all registered hooks |
| `su_dispose` | restore original classes and release resources |

all functions return `enum su_error` (`SU_OK` on success).

## license

[mit](LICENSE)
