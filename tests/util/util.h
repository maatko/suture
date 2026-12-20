#ifndef SUTURE_TEST_UTIL_H
#define SUTURE_TEST_UTIL_H

#include <suture/transform.h>
#include <suture/types.h>

// reads a whole file into a freshly allocated buffer; caller frees it
u1 *read_file(const char *path, u4 *out_len);

// copies len bytes into a fresh buffer; caller frees it
u1 *dup_bytes(const u1 *bytes, u4 len);

struct su_method *find_method(struct su_transform *transform, const char *name, const char *desc);

#endif // SUTURE_TEST_UTIL_H
