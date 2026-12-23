// @verifies VER-00070-3
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// The answers of a sequence drawn whole: each where it is given, and none below a frame that gave them all.
class TestLastAnswer : public ::testing::Test {
 protected:
  std::vector<std::string> answers(const std::string& steps, const std::string& asked = "") const {
    const std::string text =
        "package p {\n  module m {\n    class H {\n      + pick(a: int) -> int\n      + go() -> int\n    }\n    sequence H::pick {\n" +
        steps + "    }\n  }\n}\ndiagram S {\n  kind: sequence\n  include: p@m::H::pick" + asked + "\n}\n";
    const auto ws = drift::ds::api::Workspace::madeFor(metamodel, {{"a.ds", text}});
    std::vector<std::string> out;
    const auto ir = nlohmann::json::parse(ws.render("S", "ir", 0));
    for (const auto& e : ir.at("edges"))
      if (e.at("to") == "caller") out.push_back(e.at("label"));
    return out;
  }
  const drift::ds::model::Metamodel metamodel;
};

using Answers = std::vector<std::string>;

TEST_F(TestLastAnswer, AnAnswerGivenInEveryBranchIsDrawnOnce) {
  EXPECT_EQ(answers("alt a / yes {\n return 1\n } else / no {\n return 2\n }\n"), (Answers{"return 1", "return 2"}));
  EXPECT_EQ(answers("alt a {\n return 1\n } else {\n alt b {\n return 2\n } else {\n return 3\n }\n }\n"),
            (Answers{"return 1", "return 2", "return 3"}));
  EXPECT_EQ(answers("alt a {\n return 1\n } else {\n fail Gone\n }\n"), (Answers{"return 1", "fail Gone"}));
}

TEST_F(TestLastAnswer, AnAnswerABranchMayNotGiveIsDrawnBelow) {
  EXPECT_EQ(answers("alt a {\n return 1\n }\n").size(), 2u);                            // no else: it may go on
  EXPECT_EQ(answers("alt a {\n return 1\n } else {\n -> go() -> r\n }\n").size(), 2u);  // the else goes on
  EXPECT_EQ(answers("opt a {\n return 1\n }\n").size(), 2u);
  EXPECT_EQ(answers("alt a {\n return 1\n } else {\n return 2\n }\n return 3\n").size(), 3u);
  EXPECT_EQ(answers("alt a / yes {\n return 1\n } else / no {\n return 2\n }\n", " / yes"), (Answers{"1"}));  // a scenario: its path
}

}  // namespace
