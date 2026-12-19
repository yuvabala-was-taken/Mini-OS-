// Minimal dependency-free unit test harness for the host-side tests.
//
//   TEST(name) { CHECK(cond); CHECK_EQ(expected, actual); }
//
// Tests register themselves at static-initialisation time; test_main.cpp
// runs them all and exits non-zero if any check failed.
#pragma once

#include <stdint.h>
#include <stdio.h>

namespace th {

typedef void (*TestFn)();

struct TestCase {
  const char* name;
  TestFn fn;
};

void registerTest(const char* name, TestFn fn);
void reportFailure(const char* file, int line, const char* expr, long long expected,
                   long long actual, bool hasValues);

struct Registrar {
  Registrar(const char* name, TestFn fn) { registerTest(name, fn); }
};

}  // namespace th

#define TEST(name)                                         \
  static void name();                                      \
  static th::Registrar registrar_##name(#name, name);      \
  static void name()

#define CHECK(cond)                                                         \
  do {                                                                      \
    if (!(cond)) th::reportFailure(__FILE__, __LINE__, #cond, 0, 0, false); \
  } while (0)

#define CHECK_EQ(expected, actual)                                                 \
  do {                                                                             \
    long long e_ = (long long)(expected);                                          \
    long long a_ = (long long)(actual);                                            \
    if (e_ != a_)                                                                  \
      th::reportFailure(__FILE__, __LINE__, #expected " == " #actual, e_, a_, true); \
  } while (0)
