// @verifies VER-00785-1
#include <gtest/gtest.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <pthread.h>
#endif

#include <cstddef>
#include <string>

#include "drift/ds/api/Api.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// A file that nests deeper than any design is refused with a finding (REQ-00785-1).
class TestTooDeep : public ::testing::Test {
 protected:
  static std::string nested(int levels) {
    std::string text = "package p {\n";
    for (int i = 0; i < levels; ++i) text += "module m" + std::to_string(i) + " {\n";
    text += "class C { }\n";
    for (int i = 0; i < levels; ++i) text += "}\n";
    return text + "}\n";
  }
  std::string text_;
  std::string report_;
  static void run(void* self) {
    auto& t = *static_cast<TestTooDeep*>(self);
    const drift::ds::model::Metamodel metamodel;
    t.report_ = drift::ds::api::Api(metamodel).check({{"a.ds", t.text_}, {"b.ds", "package q {\n  module other {\n  }\n}\n"}});
  }
  /// One megabyte; four under the address sanitizer, whose frames are larger: 400 blocks need 1 to 2 MB there,
  /// 512 KB to 1 MB in a normal build (measured for DS-827). A thread on Linux gets 8 MB.
  static std::size_t smallStack() {
#if defined(__SANITIZE_ADDRESS__)
    return std::size_t{4} * 1024 * 1024;
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
    return std::size_t{4} * 1024 * 1024;
#endif
#endif
    return std::size_t{1024} * 1024;
  }
  /// The report of a check made on a thread with a small stack: a thread of the system's own, since std::thread
  /// cannot be given a stack size (POSIX threads, or Windows threads, DS-915).
  std::string onASmallStack(int levels) {
    text_ = nested(levels);
#if defined(_WIN32)
    HANDLE worker = CreateThread(
        nullptr, smallStack(),
        [](LPVOID self) -> DWORD {
          run(self);
          return 0;
        },
        this, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    EXPECT_NE(worker, nullptr);
    if (worker != nullptr) {
      WaitForSingleObject(worker, INFINITE);
      CloseHandle(worker);
    }
#else
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setstacksize(&attributes, smallStack());
    pthread_t worker;
    EXPECT_EQ(pthread_create(
                  &worker, &attributes,
                  [](void* self) -> void* {
                    run(self);
                    return nullptr;
                  },
                  this),
              0);
    pthread_join(worker, nullptr);
    pthread_attr_destroy(&attributes);
#endif
    return report_;
  }
};

TEST_F(TestTooDeep, AFileNestedThousandsDeepIsRefusedWithAFinding) {
  const std::string report = onASmallStack(6000);
  EXPECT_NE(report.find("E-SYNTAX"), std::string::npos);
  EXPECT_NE(report.find("levels deep here; nothing of it is read"), std::string::npos) << report;
}

TEST_F(TestTooDeep, AFileNestedAHundredDeepIsRead) { EXPECT_EQ(onASmallStack(100).find("E-SYNTAX"), std::string::npos); }

// nested(n) is a package, n modules and a class: n + 2 blocks. The limit: 400 read, 401 not
TEST_F(TestTooDeep, FourHundredBlocksAreReadAndFourHundredAndOneAreNot) {
  EXPECT_EQ(onASmallStack(398).find("E-SYNTAX"), std::string::npos);
  EXPECT_NE(onASmallStack(399).find("more than 400 levels deep"), std::string::npos);
}

}  // namespace
