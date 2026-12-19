#include "fake_clock.h"
#include "test_harness.h"

namespace fake {
uint32_t nowMs = 0;
uint32_t nowUs = 0;
}  // namespace fake

namespace th {

static const int MAX_TESTS = 256;
static TestCase tests[MAX_TESTS];
static int testCount = 0;
static int failuresInTest = 0;
static int totalFailures = 0;

void registerTest(const char* name, TestFn fn) {
  if (testCount < MAX_TESTS) tests[testCount++] = TestCase{name, fn};
}

void reportFailure(const char* file, int line, const char* expr, long long expected,
                   long long actual, bool hasValues) {
  failuresInTest++;
  totalFailures++;
  if (hasValues)
    printf("    %s:%d: CHECK_EQ(%s) failed: expected %lld, got %lld\n", file, line, expr, expected,
           actual);
  else
    printf("    %s:%d: CHECK(%s) failed\n", file, line, expr);
}

}  // namespace th

int main() {
  int failedTests = 0;
  for (int i = 0; i < th::testCount; i++) {
    th::failuresInTest = 0;
    th::tests[i].fn();
    if (th::failuresInTest) {
      failedTests++;
      printf("FAIL  %s\n", th::tests[i].name);
    } else {
      printf("ok    %s\n", th::tests[i].name);
    }
  }
  printf("\n%d tests, %d failed, %d failed checks\n", th::testCount, failedTests,
         th::totalFailures);
  return failedTests ? 1 : 0;
}
