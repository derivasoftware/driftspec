// @verifies VER-00810-1
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// How a chain of else if is drawn (REQ-00810-1): one frame, a divider per branch, every divider inside it.
class TestElseIfDrawn : public ::testing::Test {
 protected:
  nlohmann::json drawn(const std::string& branches) const {
    const std::string text =
        "package p {\n  module m {\n    function f() -> int\n    function a() -> int\n    function b() -> int\n    function c() -> int\n"
        "    sequence f {\n" +
        branches + "      return 0\n    }\n  }\n}\ndiagram S {\n  kind: sequence\n  include: p@m::f\n}\n";
    const auto ws = drift::ds::api::Workspace::madeFor(metamodel, {{"a.ds", text}});
    return nlohmann::json::parse(ws.render("S", "ir", 0));
  }
  static nlohmann::json frames(const nlohmann::json& ir) {
    nlohmann::json out = nlohmann::json::array();
    for (const auto& n : ir.at("nodes"))
      if (n.at("kind") == "frame") out.push_back(n);
    return out;
  }
  const drift::ds::model::Metamodel metamodel;
};

TEST_F(TestElseIfDrawn, AChainIsOneFrameWithADividerPerBranch) {
  const auto found = frames(drawn("      alt one {\n -> a()\n } else if two {\n } else if three {\n -> b()\n } else {\n -> c()\n }\n"));
  ASSERT_EQ(found.size(), 1u);
  EXPECT_EQ(found[0].at("label"), "alt one");
  ASSERT_EQ(found[0].at("dividers").size(), 3u);  // the empty branch has its own
  EXPECT_EQ(found[0].at("dividers")[0].at("label"), "else if two");
  EXPECT_EQ(found[0].at("dividers")[1].at("label"), "else if three");
  EXPECT_EQ(found[0].at("dividers")[2].at("label"), "else");
}

TEST_F(TestElseIfDrawn, AnEmptyLastElseIfHasARowInsideItsFrame) {
  const auto found = frames(drawn("      alt one {\n -> a()\n } else if two {\n }\n"));
  ASSERT_EQ(found.size(), 1u);
  ASSERT_EQ(found[0].at("dividers").size(), 1u);
  EXPECT_GE(found[0].at("dividers")[0].at("at").get<int>(), found[0].at("span")[0].get<int>());
  EXPECT_LE(found[0].at("dividers")[0].at("at").get<int>(), found[0].at("span")[1].get<int>());
}

}  // namespace
