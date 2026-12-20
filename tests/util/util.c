#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <suture/tracker.h>

u1 *read_file(const char *path, u4 *out_len) {
  FILE *file = fopen(path, "rb");
  if (file == NULL) {
    printf("  could not open file: %s\n", path);
    return NULL;
  }

  fseek(file, 0, SEEK_END);
  const long size = ftell(file);
  fseek(file, 0, SEEK_SET);

  if (size <= 0) {
    fclose(file);
    return NULL;
  }

  u1 *buffer = malloc((size_t)size);
  if (buffer == NULL) {
    fclose(file);
    return NULL;
  }

  const size_t read = fread(buffer, 1, (size_t)size, file);
  fclose(file);

  if (read != (size_t)size) {
    free(buffer);
    return NULL;
  }

  *out_len = (u4)size;
  return buffer;
}

u1 *dup_bytes(const u1 *bytes, const u4 len) {
  u1 *copy = malloc(len);
  if (copy != NULL)
    memcpy(copy, bytes, len);

  return copy;
}

struct su_method *find_method(struct su_transform *transform, const char *name, const char *desc) {
  for (u2 i = 0; i < transform->methods_count; i++) {
    if (strcmp(transform->methods[i].name, name) == 0 && strcmp(transform->methods[i].desc, desc) == 0)
      return &transform->methods[i];
  }

  return NULL;
}
