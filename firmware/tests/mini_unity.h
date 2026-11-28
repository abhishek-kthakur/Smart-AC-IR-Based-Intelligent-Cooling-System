// Tiny Unity-compatible test harness (subset of the API), so the host tests
// need nothing but a C++ compiler.  Supports the macros used in test_main.cpp.
#pragma once

#include <cstdio>
#include <cstring>

namespace mini_unity {
inline int& failures() { static int n = 0; return n; }
inline int& tests() { static int n = 0; return n; }
inline bool& currentFailed() { static bool f = false; return f; }
inline void fail(const char* file, int line, const char* what) {
  if (!currentFailed()) std::printf("  FAIL %s:%d: %s\n", file, line, what);
  currentFailed() = true;
}
}  // namespace mini_unity

void setUp();
void tearDown();

#define UNITY_BEGIN() (std::printf("Running core tests\n"), 0)
#define UNITY_END()                                                                   \
  (std::printf("\n%d Tests %d Failures 0 Ignored\n%s\n", mini_unity::tests(),          \
               mini_unity::failures(), mini_unity::failures() ? "FAIL" : "OK"),        \
   mini_unity::failures() ? 1 : 0)

#define RUN_TEST(fn)                                                                  \
  do {                                                                                \
    mini_unity::currentFailed() = false;                                              \
    ++mini_unity::tests();                                                            \
    setUp();                                                                          \
    fn();                                                                             \
    tearDown();                                                                       \
    if (mini_unity::currentFailed()) ++mini_unity::failures();                        \
    std::printf("%s:%s\n", #fn, mini_unity::currentFailed() ? "FAIL" : "PASS");       \
  } while (0)

#define TEST_ASSERT_TRUE(c) \
  do { if (!(c)) mini_unity::fail(__FILE__, __LINE__, "expected true: " #c); } while (0)
#define TEST_ASSERT_FALSE(c) \
  do { if (c) mini_unity::fail(__FILE__, __LINE__, "expected false: " #c); } while (0)
#define TEST_ASSERT_EQUAL(expected, actual) \
  do { if (!((expected) == (actual))) mini_unity::fail(__FILE__, __LINE__, #actual " != " #expected); } while (0)
#define TEST_ASSERT_EQUAL_STRING(expected, actual) \
  do { if (std::strcmp((expected), (actual)) != 0) mini_unity::fail(__FILE__, __LINE__, #actual " != " #expected); } while (0)
