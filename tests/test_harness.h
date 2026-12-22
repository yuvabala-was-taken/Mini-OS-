// Minimal dependency-free unit test harness for the host-side tests.
//
//   TEST(name) { CHECK(cond); CHECK_EQ(expected, actual); }
//
// Tests register themselves at static-initialisation time; test_main.c
// runs them all and exits non-zero if any check failed.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>
#include <stdio.h>

typedef void (*TestFn)(void);

typedef struct {
  const char* name;
  TestFn fn;
} TestCase;

void registerTest(const char* name, TestFn fn);
void reportFailure(const char* file, int line, const char* expr, long long expected,
                   long long actual, bool hasValues);

#define TEST(name) \
  static void name(void); \
  static void __attribute__((constructor)) register_##name(void) { registerTest(#name, name); } \
  static void name(void)

#define CHECK(cond)                                                         \
  do {                                                                      \
    if (!(cond)) reportFailure(__FILE__, __LINE__, #cond, 0, 0, false); \
  } while (0)

#define CHECK_EQ(expected, actual)                                                 \
  do {                                                                             \
    long long e_ = (long long)(expected);                                          \
    long long a_ = (long long)(actual);                                            \
    if (e_ != a_)                                                                  \
      reportFailure(__FILE__, __LINE__, #expected " == " #actual, e_, a_, true); \
  } while (0)
