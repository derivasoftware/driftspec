// @verifies VER-00404-2
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// A relation of a box with itself: what a class holds of its own type and a function that calls itself.
class TestSelfLinks : public ::testing::Test {
 protected:
  // the arrows of a drawing that start and end in one box, as "box label"
  std::set<std::string> selfLinks(const std::string& kind, const std::string& include) const {
    const std::string text =
        "package p {\n  module m {\n    class Node {\n      - refs optional parent: Node\n      - owns many children: std::vector<Node>\n"
        "      + size() -> int\n      + total() -> int\n    }\n    function walk(n: int) -> int\n    function start(n: int) -> int\n"
        "    sequence Node::total {\n      self -> self.size() -> s\n      return s\n    }\n    sequence walk {\n      -> walk(n) -> r\n   "
        "   return r\n    }\n"
        "    sequence start {\n      -> walk(n) -> r\n      return r\n    }\n  }\n}\ndiagram D {\n  kind: " +
        kind + "\n  include: " + include + "\n  show: ownership, multiplicity\n}\n";
    const auto ws = drift::ds::api::Workspace::madeFor(metamodel, {{"a.ds", text}}, drift::ds::api::Output::Drawing, "D");
    const auto ir = nlohmann::json::parse(ws.render("D", "ir", 0));
    std::set<std::string> out;
    for (const auto& e : ir.at("edges"))
      if (e.at("from") == e.at("to")) out.insert(e.at("from").get<std::string>() + " " + e.value("label", ""));
    return out;
  }
  const drift::ds::model::Metamodel metamodel;
};

TEST_F(TestSelfLinks, AClassDiagramDrawsWhatAClassHoldsOfItsOwnType) {
  const auto links = selfLinks("class", "p@m::Node");
  EXPECT_EQ(links.size(), 2u);  // the parent and the children, and not the call of its own method
  for (const auto& l : links) EXPECT_EQ(l.rfind("p@m::Node ", 0), 0u) << l;
}

TEST_F(TestSelfLinks, ACallsDiagramDrawsAFunctionThatCallsItself) {
  EXPECT_EQ(selfLinks("calls", "p@m::*"), (std::set<std::string>{"p@m::walk "}));  // not the method that calls another of its class
}

TEST_F(TestSelfLinks, AClosedBoxDrawsNothingOfWhatIsInsideIt) { EXPECT_TRUE(selfLinks("class", "p@m::*\n  close: p@m").empty()); }

}  // namespace
