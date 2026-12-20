#include <suture/asm.h>
#include <suture/code.h>
#include <suture/hook.h>
#include <suture/opcodes.h>
#include <suture/tracker.h>
#include <suture/transform.h>

#include "constant.h"
#include "internal.h"

static u1 su_cp_locate(const struct su_stream *pool, const u2 index, struct su_stream *out) {
  struct su_stream stream = *pool;
  stream.cursor = 0;

  u2 count;
  if (su_stream_r2(&stream, &count, 0) != SU_OK)
    return 0;

  if (index == 0 || index >= count)
    return 0;

  for (u2 i = 1; i < count; i++) {
    u1 tag;
    if (su_stream_r1(&stream, &tag, 0) != SU_OK)
      return 0;

    if (i == index) {
      *out = stream;
      return tag;
    }

    u4 skip;
    switch (tag) {
      case SU_CP_CLASS:
      case SU_CP_STRING:
      case SU_CP_METHOD_TYPE:
      case SU_CP_MODULE:
      case SU_CP_PACKAGE:
        skip = 2;
        break;
      case SU_CP_FIELDREF:
      case SU_CP_METHODREF:
      case SU_CP_INTERFACE_METHODREF:
      case SU_CP_NAME_AND_TYPE:
      case SU_CP_DYNAMIC:
      case SU_CP_INVOKE_DYNAMIC:
        skip = 4;
        break;
      case SU_CP_INTEGER:
      case SU_CP_FLOAT:
        skip = 4;
        break;
      case SU_CP_LONG:
      case SU_CP_DOUBLE: // long and double occupy two pool slots
        skip = 8;
        i++;
        break;
      case SU_CP_UTF8: {
        u2 length;
        if (su_stream_r2(&stream, &length, 0) != SU_OK)
          return 0;
        skip = length;
        break;
      }
      case SU_CP_METHOD_HANDLE:
        skip = 3;
        break;
      default:
        return 0;
    }

    if (stream.cursor > stream.length || skip > stream.length - stream.cursor)
      return 0;

    stream.cursor += skip;
  }

  return 0;
}

static enum su_error su_cp_methodref(const struct su_stream *pool, void **utf8, const u2 utf8_count, const u2 index, const char **owner, const char **name, const char **descriptor) {
  struct su_stream entry;
  const u1 tag = su_cp_locate(pool, index, &entry);
  if (tag != SU_CP_METHODREF && tag != SU_CP_INTERFACE_METHODREF)
    return SU_JVM_INVALID_CONSTANT_POOL;

  u2 class_index, name_and_type_index;
  if (su_stream_r2(&entry, &class_index, 0) != SU_OK || su_stream_r2(&entry, &name_and_type_index, 0) != SU_OK)
    return SU_JVM_INVALID_CONSTANT_POOL;

  struct su_stream class_entry;
  if (su_cp_locate(pool, class_index, &class_entry) != SU_CP_CLASS)
    return SU_JVM_INVALID_CONSTANT_POOL;

  u2 class_name_index;
  if (su_stream_r2(&class_entry, &class_name_index, 0) != SU_OK)
    return SU_JVM_INVALID_CONSTANT_POOL;

  struct su_stream name_and_type_entry;
  if (su_cp_locate(pool, name_and_type_index, &name_and_type_entry) != SU_CP_NAME_AND_TYPE)
    return SU_JVM_INVALID_CONSTANT_POOL;

  u2 name_index, descriptor_index;
  if (su_stream_r2(&name_and_type_entry, &name_index, 0) != SU_OK || su_stream_r2(&name_and_type_entry, &descriptor_index, 0) != SU_OK)
    return SU_JVM_INVALID_CONSTANT_POOL;

  if (class_name_index >= utf8_count || name_index >= utf8_count || descriptor_index >= utf8_count)
    return SU_JVM_INVALID_CONSTANT_POOL;

  *owner = utf8[class_name_index];
  *name = utf8[name_index];
  *descriptor = utf8[descriptor_index];

  if (*owner == NULL || *name == NULL || *descriptor == NULL)
    return SU_JVM_INVALID_CONSTANT_POOL;

  return SU_OK;
}

static int su_desc_params(const char *descriptor, char *types, const u2 max) {
  if (descriptor == NULL || descriptor[0] != '(')
    return -1;

  const char *cursor = descriptor + 1;
  u2 count = 0;

  while (*cursor != ')' && *cursor != '\0') {
    if (count >= max)
      return -1;

    types[count++] = *cursor;

    while (*cursor == '[')
      cursor++;

    if (*cursor == 'L') {
      while (*cursor != ';' && *cursor != '\0')
        cursor++;
    }

    if (*cursor == '\0')
      return -1;

    cursor++;
  }

  if (*cursor != ')')
    return -1;

  return count;
}

static struct su_attribute *su_hook_get_code_attribute(const struct su_method *method) {
  for (u2 i = 0; i < method->attributes_count; i++) {
    struct su_attribute *attribute = &method->attributes[i];
    if (strcmp(attribute->name, "Code") == 0)
      return attribute;
  }
  return NULL;
}

static enum su_error su_hook_get_flags(const struct su_method *method, u2 *flags) {
  struct su_stream stream = method->chunk->stream;

  stream.cursor = 0;
  return su_stream_r2(&stream, flags, 0);
}

static enum su_error su_hook_var(struct su_code *code, struct su_insn *position, const u1 opcode, const u2 var) {
  enum su_error status = SU_OK;

  struct su_insn *insn = NULL;
  SU_TRY(status, su_asm_insn(&insn, opcode));

  insn->var = var;
  return su_asm_insert_before(&code->instructions, position, insn);
}

enum su_error su_hook_detour(const struct su_hook *hook, struct su_transform *transform, struct su_method *method) {
  if (hook == NULL || transform == NULL || method == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  if (transform->access_flags & ACC_INTERFACE)
    return SU_DETOUR_INVALID_TARGET;

  const struct su_attribute *code_attribute = su_hook_get_code_attribute(method);
  if (code_attribute == NULL)
    return SU_CLASS_CODE_MISSING;

  enum su_error status = SU_OK;

  u2 flags;
  SU_TRY(status, su_hook_get_flags(method, &flags));

  struct su_chunk *code_chunk = code_attribute->chunk;

  const u2 method_index = (u2)(method - transform->methods);
  const u2 attribute_index = (u2)(code_attribute - method->attributes);

  struct su_attribute *jump_attributes = calloc(1, sizeof(struct su_attribute));
  if (jump_attributes == NULL)
    return SU_MEMORY_ALLOCATION_FAILURE;

  struct su_stream *jump_stream = NULL;
  SU_TRY_CATCH(status, su_add_method(transform, hook->jump, hook->signature, ACC_PRIVATE | (flags & ACC_STATIC ? ACC_STATIC : ACC_FINAL) | (flags & ACC_STRICT), &jump_stream), exit);
  SU_TRY_CATCH(status, su_stream_w2(jump_stream, 1, 0), exit);

  method = &transform->methods[method_index];

  struct su_method *jump = &transform->methods[transform->methods_count - 1];
  jump_attributes[0] = method->attributes[attribute_index];

  jump->attributes = jump_attributes;
  jump->attributes_count = 1;

  jump_attributes = NULL;

  if (code_chunk->next == NULL || jump->chunk->next == NULL) {
    status = SU_STREAM_INVALID_CHUNK;
    goto exit;
  }

  code_chunk->prev->next = code_chunk->next;
  code_chunk->next->prev = code_chunk->prev;

  code_chunk->prev = jump->chunk;
  code_chunk->next = jump->chunk->next;

  jump->chunk->next->prev = code_chunk;
  jump->chunk->next = code_chunk;

  for (u2 i = attribute_index; i + 1 < method->attributes_count; i++)
    method->attributes[i] = method->attributes[i + 1];

  method->attributes_count--;

  struct su_stream *stream = &method->chunk->stream;
  stream->cursor = 0;

  SU_TRY_CATCH(status, su_stream_w2(stream, flags | ACC_NATIVE, 0), exit);
  SU_TRY_CATCH(status, su_stream_w2(stream, method->attributes_count, sizeof(u2) * 2), exit);

  stream->cursor = stream->length;

exit:
  SU_FREE(jump_attributes);
  return status;
}

static bool su_hook_is_return(const u1 opcode) {
  return opcode >= IRETURN && opcode <= RETURN;
}

static u2 su_hook_return_size(const u1 opcode) {
  if (opcode == RETURN)
    return 0;

  return (opcode == LRETURN || opcode == DRETURN) ? 2 : 1;
}

enum su_error su_hook_trampoline(const struct su_hook *hook, struct su_transform *transform, struct su_method *method) {
  if (hook == NULL || transform == NULL || method == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  if (transform->access_flags & ACC_INTERFACE)
    return SU_DETOUR_INVALID_TARGET;

  const struct su_attribute *code_attribute = su_hook_get_code_attribute(method);
  if (code_attribute == NULL)
    return SU_CLASS_CODE_MISSING;

  enum su_error status = SU_OK;

  u2 flags;
  SU_TRY(status, su_hook_get_flags(method, &flags));

  const bool is_static = (flags & ACC_STATIC) != 0;

  struct su_chunk *code_chunk = code_attribute->chunk;
  struct su_stream code_stream = code_chunk->stream;

  code_stream.cursor = 0;

  struct su_code code = { 0 };
  SU_TRY(status, su_code_parse(&code, transform->constant_pool, transform->constant_pool_count, &code_stream));

  struct su_stream assembled = { 0 };

  struct su_stream *jump_stream = NULL;
  SU_TRY_CATCH(status, su_add_method(transform, hook->jump, hook->jump_signature, ACC_PRIVATE | ACC_NATIVE | (is_static ? ACC_STATIC : ACC_FINAL), &jump_stream), exit);
  SU_TRY_CATCH(status, su_stream_w2(jump_stream, 0, 0), exit);

  u2 name_index, desc_index, name_and_type_index, jump_index;
  SU_TRY_CATCH(status, su_const_add_utf8(transform, hook->jump, &name_index), exit);
  SU_TRY_CATCH(status, su_const_add_utf8(transform, hook->jump_signature, &desc_index), exit);
  SU_TRY_CATCH(status, su_const_add_name_and_type(transform, name_index, desc_index, &name_and_type_index), exit);
  SU_TRY_CATCH(status, su_const_add_methodref(transform, transform->this_class, name_and_type_index, &jump_index), exit);

  struct su_insn *position = code.instructions;
  u2 base = 0;

  if (hook->point == SU_HOOK_TAIL) {
    struct su_insn *last_return = NULL;
    for (struct su_insn *insn = code.instructions; insn != NULL; insn = insn->next) {
      if (insn->type == SU_INSN && su_hook_is_return(insn->opcode))
        last_return = insn;
    }

    if (last_return == NULL) {
      status = SU_CLASS_CODE_MISSING;
      goto exit;
    }

    position = last_return;
    base = su_hook_return_size(last_return->opcode);
  }

  u2 slot = 0;

  if (!is_static) {
    SU_TRY_CATCH(status, su_hook_var(&code, position, ALOAD, slot++), exit);
  }

  const char *type = hook->signature + 1;
  while (*type != ')' && *type != '\0') {
    u1 opcode = ILOAD;
    u2 size = 1;

    switch (*type) {
      case 'J':
        opcode = LLOAD;
        size = 2;
        break;
      case 'D':
        opcode = DLOAD;
        size = 2;
        break;
      case 'F':
        opcode = FLOAD;
        break;
      case 'L':
      case '[':
        opcode = ALOAD;
        break;
      default:
        break;
    }

    while (*type == '[')
      type++;

    if (*type == 'L') {
      while (*type != ';' && *type != '\0')
        type++;
    }

    if (*type != '\0')
      type++;

    SU_TRY_CATCH(status, su_hook_var(&code, position, opcode, slot), exit);
    slot += size;
  }

  struct su_insn *call = NULL;
  SU_TRY_CATCH(status, su_asm_insn(&call, is_static ? INVOKESTATIC : INVOKESPECIAL), exit);

  call->method.constant = jump_index;
  SU_TRY_CATCH(status, su_asm_insert_before(&code.instructions, position, call), exit);

  if (code.max_stack < base + slot)
    code.max_stack = (u2)(base + slot);

  SU_TRY_CATCH(status, su_code_build(&code, &assembled), exit);

  SU_FREE(code_chunk->stream.buffer);
  code_chunk->stream = assembled;

exit:
  if (status != SU_OK)
    SU_FREE(assembled.buffer);

  su_code_dispose(&code);
  return status;
}

static u1 su_source_load(const char descriptor) {
  switch (descriptor) {
    case 'J':
      return LLOAD;
    case 'F':
      return FLOAD;
    case 'D':
      return DLOAD;
    case 'L':
    case '[':
      return ALOAD;
    default:
      return ILOAD;
  }
}

static u1 su_source_store(const char descriptor) {
  switch (descriptor) {
    case 'J':
      return LSTORE;
    case 'F':
      return FSTORE;
    case 'D':
      return DSTORE;
    case 'L':
    case '[':
      return ASTORE;
    default:
      return ISTORE;
  }
}

static u2 su_source_width(const char descriptor) {
  return (descriptor == 'J' || descriptor == 'D') ? 2 : 1;
}

static enum su_error su_hook_simple(struct su_code *code, struct su_insn *position, const struct su_hook *hook, const u2 jump_index) {
  enum su_error status = SU_OK;

  for (u2 i = 0; i < hook->sources_count; i++) {
    const struct su_source *source = &hook->sources[i];
    SU_TRY(status, su_hook_var(code, position, su_source_load(source->descriptor[0]), source->index));
  }

  struct su_insn *call = NULL;
  SU_TRY(status, su_asm_insn(&call, INVOKESTATIC));

  call->method.constant = jump_index;
  return su_asm_insert_before(&code->instructions, position, call);
}

static enum su_error su_hook_capture(struct su_code *code, struct su_insn *position, const struct su_hook *hook, const u2 jump_index, const char *callee, const bool has_receiver, const bool reload) {
  enum su_error status = SU_OK;

  char params[256];
  const int params_count = su_desc_params(callee, params, sizeof(params));
  if (params_count < 0)
    return SU_CLASS_CODE_INVALID_CONSTANT;

  const u2 base = code->max_locals;
  const u2 receiver_slot = base;

  u2 slots[256];
  u2 offset = has_receiver ? 1 : 0;
  for (int i = 0; i < params_count; i++) {
    slots[i] = (u2)(base + offset);
    offset = (u2)(offset + su_source_width(params[i]));
  }

  for (int i = params_count - 1; i >= 0; i--)
    SU_TRY(status, su_hook_var(code, position, su_source_store(params[i]), slots[i]));

  if (has_receiver)
    SU_TRY(status, su_hook_var(code, position, ASTORE, receiver_slot));

  for (u2 i = 0; i < hook->sources_count; i++) {
    const struct su_source *source = &hook->sources[i];

    if (source->kind == SU_SOURCE_ARGUMENT) {
      if (source->index >= (u2)params_count)
        return SU_CLASS_CODE_INVALID_OPERAND;

      SU_TRY(status, su_hook_var(code, position, su_source_load(params[source->index]), slots[source->index]));
    } else {
      SU_TRY(status, su_hook_var(code, position, su_source_load(source->descriptor[0]), source->index));
    }
  }

  struct su_insn *call = NULL;
  SU_TRY(status, su_asm_insn(&call, INVOKESTATIC));

  call->method.constant = jump_index;
  SU_TRY(status, su_asm_insert_before(&code->instructions, position, call));

  if (reload) {
    if (has_receiver)
      SU_TRY(status, su_hook_var(code, position, ALOAD, receiver_slot));

    for (int i = 0; i < params_count; i++)
      SU_TRY(status, su_hook_var(code, position, su_source_load(params[i]), slots[i]));
  }

  return status;
}

static bool su_hook_returns_void(const char *descriptor) {
  const char *end = strchr(descriptor, ')');
  return end != NULL && end[1] == 'V' && end[2] == '\0';
}

enum su_error su_hook_before(const struct su_hook *hook, struct su_transform *transform, struct su_method *method) {
  if (hook == NULL || transform == NULL || method == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  if (transform->access_flags & ACC_INTERFACE)
    return SU_DETOUR_INVALID_TARGET;

  if (transform->chunks == NULL || transform->chunks->next == NULL)
    return SU_MISSING_REQUIRED_PARAMETERS;

  const struct su_attribute *code_attribute = su_hook_get_code_attribute(method);
  if (code_attribute == NULL)
    return SU_CLASS_CODE_MISSING;

  enum su_error status = SU_OK;

  struct su_chunk *code_chunk = code_attribute->chunk;
  struct su_stream code_stream = code_chunk->stream;

  code_stream.cursor = 0;

  struct su_code code = { 0 };
  SU_TRY(status, su_code_parse(&code, transform->constant_pool, transform->constant_pool_count, &code_stream));

  struct su_stream assembled = { 0 };

  struct su_stream *jump_stream = NULL;
  SU_TRY_CATCH(status, su_add_method(transform, hook->jump, hook->jump_signature, ACC_PRIVATE | ACC_STATIC | ACC_NATIVE, &jump_stream), exit);
  SU_TRY_CATCH(status, su_stream_w2(jump_stream, 0, 0), exit);

  u2 name_index, desc_index, name_and_type_index, jump_index;
  SU_TRY_CATCH(status, su_const_add_utf8(transform, hook->jump, &name_index), exit);
  SU_TRY_CATCH(status, su_const_add_utf8(transform, hook->jump_signature, &desc_index), exit);
  SU_TRY_CATCH(status, su_const_add_name_and_type(transform, name_index, desc_index, &name_and_type_index), exit);
  SU_TRY_CATCH(status, su_const_add_methodref(transform, transform->this_class, name_and_type_index, &jump_index), exit);

  const struct su_stream *pool = &transform->chunks->next->stream;

  u2 added_stack = 0;
  bool captures = false;
  for (u2 i = 0; i < hook->sources_count; i++) {
    added_stack = (u2)(added_stack + su_source_width(hook->sources[i].descriptor[0]));
    if (hook->sources[i].kind == SU_SOURCE_ARGUMENT)
      captures = true;
  }

  const bool filtered = hook->before_owner != NULL || hook->before_name != NULL || hook->before_desc != NULL;

  const bool needs_callee = filtered || captures || hook->before_place == SU_PLACE_REPLACE;

  u2 ordinal = 0;
  u2 matched = 0;

  struct su_insn *insn = code.instructions;
  while (insn != NULL) {
    struct su_insn *next = insn->next;

    if (insn->opcode != hook->before_opcode) {
      insn = next;
      continue;
    }

    const char *owner = NULL, *name = NULL, *descriptor = NULL;
    if (needs_callee) {
      if (insn->type != SU_INSN_METHOD || su_cp_methodref(pool, transform->constant_pool, transform->constant_pool_count, insn->method.constant, &owner, &name, &descriptor) != SU_OK) {
        insn = next;
        continue;
      }
    }

    if (filtered) {
      if ((hook->before_owner != NULL && strcmp(owner, hook->before_owner) != 0) || (hook->before_name != NULL && strcmp(name, hook->before_name) != 0) || (hook->before_desc != NULL && strcmp(descriptor, hook->before_desc) != 0)) {
        insn = next;
        continue;
      }
    }

    if (hook->before_occurrence != SU_MATCH_ALL && (u2)(hook->before_occurrence - 1) != ordinal++) {
      insn = next;
      continue;
    }

    const bool has_receiver = insn->opcode != INVOKESTATIC;

    switch (hook->before_place) {
      case SU_PLACE_REPLACE:
        if (!su_hook_returns_void(descriptor)) {
          status = SU_DETOUR_INVALID_TARGET;
          goto exit;
        }

        SU_TRY_CATCH(status, su_hook_capture(&code, next, hook, jump_index, descriptor, has_receiver, false), exit);
        insn->type = SU_INSN;
        insn->opcode = NOP;
        break;
      case SU_PLACE_AFTER:
        SU_TRY_CATCH(status, su_hook_simple(&code, next, hook, jump_index), exit);
        break;
      case SU_PLACE_BEFORE:
      default:
        if (captures) {
          SU_TRY_CATCH(status, su_hook_capture(&code, insn, hook, jump_index, descriptor, has_receiver, true), exit);
        } else {
          SU_TRY_CATCH(status, su_hook_simple(&code, insn, hook, jump_index), exit);
        }
        break;
    }

    matched++;
    insn = next;
  }

  if (matched > 0) {
    const u4 peak = (u4)code.max_stack + added_stack;
    if (peak > UINT16_MAX) {
      status = SU_CLASS_CODE_INVALID_OPERAND;
      goto exit;
    }

    code.max_stack = (u2)peak;
  }

  SU_TRY_CATCH(status, su_code_build(&code, &assembled), exit);

  SU_FREE(code_chunk->stream.buffer);
  code_chunk->stream = assembled;

exit:
  if (status != SU_OK)
    SU_FREE(assembled.buffer);

  su_code_dispose(&code);
  return status;
}

char *su_hook_jump_name(const char *name) {
  if (name == NULL)
    return NULL;

  const char *prefix = "__suture_jump__";
  const size_t length = strlen(prefix) + strlen(name);

  char *original_name = malloc(length + 1);
  if (original_name == NULL)
    return NULL;

  snprintf(original_name, length + 1, "%s%s", prefix, name);
  return original_name;
}

char *su_hook_jump_signature(const enum su_hook_type type, const char *signature) {
  if (signature == NULL || signature[0] != '(')
    return NULL;

  const char *end = strchr(signature, ')');
  if (end == NULL)
    return NULL;

  if (type == SU_HOOK_DETOUR)
    return strdup(signature);

  const size_t length = (size_t)(end - signature) + 1;

  char *jump_signature = malloc(length + 2);
  if (jump_signature == NULL)
    return NULL;

  memcpy(jump_signature, signature, length);

  jump_signature[length] = 'V';
  jump_signature[length + 1] = '\0';

  return jump_signature;
}
