#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/Callers.hpp"

namespace {

/// Every way to reach a function (DS-677), over inih and the calltree corpus.
class TestCallers : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void read(const std::string& corpus) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/" + corpus)) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }
};

TEST_F(TestCallers, TheCallSitesIntoAFunctionNameTheirCaller) {
  read("inih");
  const drift::ds::query::Callers callers(model);
  const auto& into = callers.of("inih@ini::ini_strncpy0");
  ASSERT_EQ(into.size(), 2u);  // [section] and [pair], both in ini_parse_stream
  for (const auto& site : into) EXPECT_EQ(site.caller, "inih@ini::ini_parse_stream");
  EXPECT_EQ(callers.of("inih@ini::ini_handler::call").size(), 2u);  // through the parameter handler
}

TEST_F(TestCallers, AnEntryIsPublicAndCalledByNothing) {
  read("inih");
  const drift::ds::query::Callers callers(model);
  EXPECT_TRUE(callers.entry("inih@ini::ini_parse"));
  EXPECT_TRUE(callers.entry("inih@ini::ini_parse_string"));
  EXPECT_FALSE(callers.entry("inih@ini::ini_parse_file"));     // public, but ini_parse calls it
  EXPECT_FALSE(callers.entry("inih@ini::ini_reader_string"));  // nothing calls it, but it is private
}

TEST_F(TestCallers, OneStackPerWayFromTheFunctionToAnEntry) {
  read("inih");
  std::size_t more = 0;
  const auto stacks = drift::ds::query::Callers(model).stacks("inih@ini::ini_strncpy0", 24, more);
  ASSERT_EQ(stacks.size(), 4u);  // two entries times two call sites
  EXPECT_EQ(more, 0u);
  for (const auto& s : stacks) {
    EXPECT_EQ(s.frames.front(), "inih@ini::ini_strncpy0");
    EXPECT_EQ(s.frames.size(), 4u);
    EXPECT_EQ(s.sites.size(), 3u);
    EXPECT_FALSE(s.recursion);
  }
  EXPECT_EQ(stacks[0].sites[0], "⟳ [section]");
}

TEST_F(TestCallers, ALimitCountsTheWaysItLeavesOut) {
  read("inih");
  std::size_t more = 0;
  EXPECT_EQ(drift::ds::query::Callers(model).stacks("inih@ini::ini_strncpy0", 3, more).size(), 3u);
  EXPECT_EQ(more, 1u);
}

TEST_F(TestCallers, AWayThatTurnsBackOnItselfEndsThereMarked) {
  read("calltree");
  std::size_t more = 0;
  bool turned = false;
  for (const auto& s : drift::ds::query::Callers(model).stacks("walk@tree::load", 24, more))
    if (s.recursion) {
      turned = true;
      EXPECT_EQ(s.frames.back(), "walk@tree::visit");
    }
  EXPECT_TRUE(turned);
}

}  // namespace
