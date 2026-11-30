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
#include "drift/ds/query/CallTree.hpp"

namespace {

using drift::ds::query::CallNode;
using drift::ds::query::Exit;

/// A behaviour's call chain and where each failure leaves it (DS-675), over the calltree corpus and inih.
class TestCallTree : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void read(const std::string& corpus) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/" + corpus)) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  static bool has(const CallNode& node, const std::string& scenario, const std::string& from) {
    for (const Exit& e : node.exits)
      if (e.scenario == scenario && e.from == from) return true;
    return false;
  }
};

TEST_F(TestCallTree, ChildrenAreTheCallsInTheOrderWrittenEachSayingWhereItSits) {
  read("inih");
  const CallNode root = drift::ds::query::CallTree(model).of("inih@ini::ini_parse", 1000);
  ASSERT_EQ(root.children.size(), 3u);
  EXPECT_EQ(root.children[0].written, "fopen");
  EXPECT_EQ(root.children[1].written, "ini_parse_file");
  EXPECT_EQ(root.children[2].written, "fclose");
  const CallNode& stream = root.children[1].children.at(0);
  EXPECT_EQ(stream.written, "ini_parse_stream");
  EXPECT_EQ(stream.loops, std::vector<std::string>{"each line the reader gives"});
  EXPECT_EQ(stream.children.back().label, "⟳ [pair]");
  EXPECT_EQ(stream.children.back().through, "handler");
}

TEST_F(TestCallTree, LevelsBoundTheDepth) {
  read("inih");
  const CallNode root = drift::ds::query::CallTree(model).of("inih@ini::ini_parse", 1);
  ASSERT_EQ(root.children.size(), 3u);
  EXPECT_TRUE(root.children[1].children.empty());  // ini_parse_file is a leaf at one level
}

TEST_F(TestCallTree, AnExitStartsWhereAScenarioReturnsAndPassesUpThroughACallerThatReturnsIt) {
  read("inih");
  const CallNode root = drift::ds::query::CallTree(model).of("inih@ini::ini_parse", 1000);
  EXPECT_TRUE(has(root, "open-failed", ""));                // starts in ini_parse
  EXPECT_TRUE(has(root.children[1], "read-failed", ""));    // starts in ini_parse_file
  EXPECT_TRUE(has(root, "read-failed", "ini_parse_file"));  // ini_parse returns what ini_parse_file gave it
  EXPECT_TRUE(root.children[1].children[0].exits.empty());  // a plain return ends no scenario
}

TEST_F(TestCallTree, AFailPassesUpUnlessAnAttemptHandlesItAndAReturnOnlyWhenReturned) {
  read("calltree");
  const CallNode main = drift::ds::query::CallTree(model).of("walk@tree::main", 1000);
  const CallNode& visit = main.children.at(0);
  EXPECT_TRUE(has(visit, "unreadable", "load"));  // visit handles nothing
  EXPECT_FALSE(has(visit, "empty", "load"));      // visit returns 0, not what load gave
  EXPECT_TRUE(has(main, "unreadable", ""));       // main's handler returns 1
  EXPECT_TRUE(has(main, "empty", "load"));        // through scan, which returns load's code
  int unreadable = 0;
  for (const Exit& e : main.exits) unreadable += e.scenario == "unreadable" && e.from == "load";
  EXPECT_EQ(unreadable, 1);  // through scan only: the attempt holds visit's, and said once
}

TEST_F(TestCallTree, ACallBackToAFunctionOnThePathEndsItThere) {
  read("calltree");
  const CallNode main = drift::ds::query::CallTree(model).of("walk@tree::main", 1000);
  const CallNode& again = main.children.at(0).children.at(0);
  EXPECT_EQ(again.written, "visit");
  EXPECT_TRUE(again.recursion);
  EXPECT_TRUE(again.children.empty());
}

}  // namespace
