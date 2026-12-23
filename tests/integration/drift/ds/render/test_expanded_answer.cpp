// @verifies VER-00070-3
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// What an expanded call returns is drawn: in its reply, or in its body when a branch has an answer of its own.
class TestExpandedAnswer : public ::testing::Test {
 protected:
  std::vector<std::string> labels(const std::string& asked, const std::string& depth = "*") const {
    const std::string text =
        "package p {\n  module m {\n    class Desk {\n      + sell() -> int\n      + same() -> int\n      + take() -> bool\n    }\n"
        "    class Shell {\n      - desk: Desk\n      + buy() -> int\n      + name() -> int\n    }\n"
        "    sequence Desk::sell {\n      -> take() -> held\n      opt nothing / sold-out {\n        return 1\n      }\n      return 0\n   "
        " }\n"
        "    sequence Desk::same {\n      -> take() -> held\n      return code\n    }\n"
        "    sequence Shell::buy {\n      self -> desk.sell() -> code\n      return code\n    }\n"
        "    sequence Shell::buy / sold-out {\n      self -> desk.sell() / sold-out -> code\n      return code\n    }\n"
        "    sequence Shell::name {\n      self -> desk.same() -> code\n      return code\n    }\n  }\n}\n"
        "diagram S {\n  kind: sequence\n  include: p@m::Shell::" +
        asked + "\n  depth: " + depth + "\n}\n";
    const auto ws = drift::ds::api::Workspace::madeFor(metamodel, {{"a.ds", text}});
    std::vector<std::string> out;
    const auto ir = nlohmann::json::parse(ws.render("S", "ir", 0));
    for (const auto& e : ir.at("edges")) out.push_back(e.at("label"));
    return out;
  }
  const drift::ds::model::Metamodel metamodel;
};

using Labels = std::vector<std::string>;

TEST_F(TestExpandedAnswer, TheReplyOfAScenarioSaysWhatThePathReturns) {
  EXPECT_EQ(labels("buy / sold-out"), (Labels{"buy()", "sell() / sold-out", "take()", "held", "code = 1", "code"}));
  EXPECT_EQ(labels("name"), (Labels{"name()", "same()", "take()", "held", "code", "code"}));         // one name for both
  EXPECT_EQ(labels("buy / sold-out", "0"), (Labels{"buy()", "sell() / sold-out", "code", "code"}));  // not expanded: as ever
}

TEST_F(TestExpandedAnswer, AnAnswerAfterABranchsOwnIsDrawnInTheBody) {
  EXPECT_EQ(labels("buy"), (Labels{"buy()", "sell()", "take()", "held", "return 1", "return 0", "code", "code"}));
}

}  // namespace
