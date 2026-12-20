#ifndef SUTURE_TEST_H
#define SUTURE_TEST_H

#include <stdio.h>
#include <stdlib.h>

static int su_test_checks = 0;
static int su_test_failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    su_test_checks++;                                                  \
    if (!(cond)) {                                                     \
      su_test_failures++;                                              \
      printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
    }                                                                  \
  } while (0)

#define CHECK_EQ(actual, expected)                                     \
  do {                                                                 \
    su_test_checks++;                                                  \
    const long long su_a = (long long)(actual);                        \
    const long long su_e = (long long)(expected);                      \
    if (su_a != su_e) {                                                \
      su_test_failures++;                                              \
      printf("  FAIL %s:%d: %s == %s (got %lld, expected %lld)\n",     \
             __FILE__, __LINE__, #actual, #expected, su_a, su_e);      \
    }                                                                  \
  } while (0)

#define CHECK_OK(expr) CHECK_EQ((expr), SU_OK)

#define RUN(fn)             \
  do {                      \
    printf("- %s\n", #fn);  \
    fn();                   \
  } while (0)

#define TEST_SUMMARY()                                                 \
  (printf("%s: %d checks, %d failures\n",                              \
          su_test_failures ? "FAILED" : "PASSED",                      \
          su_test_checks, su_test_failures),                           \
   su_test_failures == 0 ? 0 : 1)

#endif // SUTURE_TEST_H
