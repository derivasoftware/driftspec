// @verifies VER-00405-2
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/query/Calls.hpp"
#include "drift/ds/query/ExitFlow.hpp"

namespace {

/// How a function can end is said the same however deep its call tree is drawn.
class TestCallTreeExits : public ::testing::Test {
 protected:
  // the exits the root's box says, at a depth
  std::set<std::string> root(const std::string& sequences, const std::string& depth) const {
    const std::string text =
        "package p {\n  module m {\n    function main(n: int) -> int\n    function mid(n: int) -> int\n    function leaf(n: int) -> int\n" +
        sequences + "  }\n}\ndiagram T {\n  kind: calltree\n  include: p@m::main\n  depth: " + depth + "\n}\n";
    const auto ws = drift::ds::api::Workspace::madeFor(metamodel, {{"a.ds", text}});
    std::set<std::string> out;
    const auto ir = nlohmann::json::parse(ws.render("T", "ir", 0));
    for (const auto& n : ir.at("nodes")) {
      if (n.at("label") != "main" || !n.contains("sections")) continue;
      for (const auto& section : n.at("sections"))
        for (const auto& line : section) out.insert(line.get<std::string>());
      break;  // the root is the first of its name
    }
    return out;
  }
  const drift::ds::model::Metamodel metamodel;
};

TEST_F(TestCallTreeExits, AFunctionSaysItsExitsAtAnyDepth) {
  const std::string chain =
      "    sequence leaf {\n      opt n is negative / negative {\n        fail Negative\n      }\n      return n\n    }\n"
      "    sequence mid {\n      -> leaf(n) -> r\n      return r\n    }\n    sequence main {\n      -> mid(n) -> r\n      return 0\n    "
      "}\n";
  const std::set<std::string> all = root(chain, "*");
  EXPECT_EQ(all.size(), 1u);
  for (const std::string depth : {"0", "1", "2"}) EXPECT_EQ(root(chain, depth), all) << depth;
}

TEST_F(TestCallTreeExits, ARecursionSaysTheSameExitsHoweverDeepItIsDrawn) {
  const std::string cycle =
      "    sequence leaf {\n      -> mid(n) -> r\n      fail Deep\n    }\n"
      "    sequence mid {\n      opt n is odd / odd {\n        fail Odd\n      }\n      -> leaf(n) -> r\n      return r\n    }\n"
      "    sequence main {\n      -> leaf(n) -> a\n      -> mid(n) -> r\n      return 0\n    }\n";
  const std::set<std::string> all = root(cycle, "*");
  EXPECT_GE(all.size(), 2u);
  for (const std::string depth : {"0", "1", "2", "3"}) EXPECT_EQ(root(cycle, depth), all) << depth;
}

/// Functions that each call all the others and fail in a way of their own: every path through them is a factorial.
std::string circle(int functions) {
  std::string text = "package p {\n  module m {\n";
  for (int i = 0; i < functions; ++i) text += "    function f" + std::to_string(i) + "(n: int) -> int\n";
  for (int i = 0; i < functions; ++i) {
    text += "    sequence f" + std::to_string(i) + " {\n";
    for (int j = 0; j < functions; ++j)
      if (j != i) text += "      -> f" + std::to_string(j) + "(n) -> r" + std::to_string(j) + "\n";
    text += "      opt bad / bad {\n        fail Bad" + std::to_string(i) + "\n      }\n      return n\n    }\n";
  }
  return text + "  }\n}\ndiagram T {\n  kind: calltree\n  include: p@m::f0\n}\n";
}

TEST_F(TestCallTreeExits, ACircleOfFunctionsCostsRoundsOverItsCallsAndNoWalkOfItsPaths) {
  const int functions = 12;
  const auto ws = drift::ds::api::Workspace::madeFor(metamodel, {{"a.ds", circle(functions)}});
  const drift::ds::query::Calls calls(ws.model());
  drift::ds::query::ExitFlow flow(calls);
  flow.follow("p@m::f0");
  EXPECT_LE(flow.steps(), static_cast<std::size_t>(functions * (functions - 1) * functions));  // a call, once a round
  EXPECT_EQ(flow.of("p@m::f0").size(), static_cast<std::size_t>(functions));                   // its own, and every other's
  EXPECT_FALSE(ws.render("T", "ir", 0).empty());
}

TEST_F(TestCallTreeExits, AFunctionInACircleSaysTheExitsOfTheOthers) {
  const auto ws = drift::ds::api::Workspace::madeFor(metamodel, {{"a.ds", circle(3)}});
  const drift::ds::query::Calls calls(ws.model());
  drift::ds::query::ExitFlow flow(calls);
  flow.follow("p@m::f0");
  for (const std::string f : {"f0", "f1", "f2"}) {
    std::set<std::string> fails;
    for (const auto& exit : flow.of("p@m::" + f)) fails.insert(exit.fails);
    EXPECT_EQ(fails, (std::set<std::string>{"Bad0", "Bad1", "Bad2"})) << f;
  }
}

}  // namespace
