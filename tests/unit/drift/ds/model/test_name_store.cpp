#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <thread>

#include "drift/ds/model/Names.hpp"

namespace {

using drift::ds::model::Names;

/// Every name the models of one run keep, each once, where it never moves (DS-1322).
class TestNameStore : public ::testing::Test {
 protected:
  Names names;
};

TEST_F(TestNameStore, ANameIsKeptOnceUnderOneId) {
  const Names::Id a = names.intern("p@m::A");
  EXPECT_EQ(names.intern(std::string("p@m::A")), a);
  EXPECT_NE(names.intern("p@m::B"), a);
  EXPECT_EQ(names.size(), 2u);
  EXPECT_EQ(names.text(a), "p@m::A");
}

TEST_F(TestNameStore, FindAddsNothing) {
  EXPECT_EQ(names.find("p@m::A"), Names::kNone);
  EXPECT_EQ(names.size(), 0u);
  const Names::Id a = names.intern("p@m::A");
  EXPECT_EQ(names.find("p@m::A"), a);
}

TEST_F(TestNameStore, ItsTextNeverMovesWhateverIsAddedAfter) {
  const std::string_view kept = names.held("app@core::Engine");
  const char* where = kept.data();
  for (int i = 0; i < 100000; ++i) names.intern("p@m::Class" + std::to_string(i));  // blocks added, the table grown
  EXPECT_EQ(names.held("app@core::Engine").data(), where);
  EXPECT_EQ(kept, "app@core::Engine");
  EXPECT_EQ(names.find("p@m::Class99999"), names.intern("p@m::Class99999"));
}

TEST_F(TestNameStore, ALongNameIsKeptWholeInABlockOfItsOwn) {
  const std::string longName(40000, 'x');
  const std::string_view before = names.held("p@m::A");
  const std::string_view kept = names.held(longName);
  EXPECT_EQ(kept, longName);
  EXPECT_EQ(names.held("p@m::B"), "p@m::B");  // the shared block goes on after it
  EXPECT_EQ(before, "p@m::A");
  EXPECT_EQ(names.bytes(), longName.size() + 12);
}

TEST_F(TestNameStore, AViewOfANameItHoldsInternsAsThatName) {
  const std::string_view kept = names.held("p@m::A");
  EXPECT_EQ(names.intern(kept), names.find("p@m::A"));
  EXPECT_EQ(names.size(), 1u);
}

TEST_F(TestNameStore, TheEmptyNameIsAName) {
  const Names::Id none = names.intern("");
  EXPECT_EQ(names.text(none), "");
  EXPECT_EQ(names.find(""), none);
}

#ifndef NDEBUG
TEST_F(TestNameStore, AnotherThreadIsRefusedInADebugBuild) {
  // single-threaded by contract (CST-00732-1): a server that asked from another thread fails here, not in a race
  bool refused = false;
  std::thread other([&] {
    try {
      names.intern("p@m::A");
    } catch (const std::logic_error&) {
      refused = true;
    }
  });
  other.join();
  EXPECT_TRUE(refused);
}
#endif

}  // namespace
