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

namespace {

/// A qualified message no scope resolves (DS-998): one that names a box of the design from the wrong place is
/// W-MSG-UNRESOLVED, one to a box that offers no such operation W-MSG-UNDECLARED, and one that names nothing designed
/// is a library's call, text (DS-18).
class TestUnresolvedMessages : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void load(const std::string& text) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("m.ds", text);
    ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  std::vector<std::string> said(const std::string& code) const {
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == code) out.push_back(f.message);
    return out;
  }
};

// @verifies VER-00959-1
TEST_F(TestUnresolvedMessages, AMessageToADesignBoxFromTheWrongPlaceIsAFindingAndALibraryCallIsNot) {
  load(
      "package app {\n  module tasks {\n    module rows {\n      function gather(x: int) -> int\n    }\n  }\n"
      "  module commands {\n    module inspect {\n      function listing(x: int) -> int\n"
      "      sequence listing {\n        -> nosuch::thing(x)\n        -> rows::gather(x)\n"
      "        -> tasks::rows::gather(x)\n        -> tasks::rows::scatter(x)\n"
      "        -> rows::parse(x)\n      }\n    }\n  }\n}\n");
  const auto unresolved = said("W-MSG-UNRESOLVED");
  ASSERT_EQ(unresolved.size(), 1u);
  EXPECT_EQ(unresolved[0],
            "listing calls rows::gather, which does not resolve from app@commands::inspect: the design's rows is "
            "app@tasks::rows, written tasks::rows::gather from here");
  const auto undeclared = said("W-MSG-UNDECLARED");
  ASSERT_EQ(undeclared.size(), 1u);
  EXPECT_EQ(undeclared[0], "listing calls tasks::rows::scatter, which app@tasks::rows does not declare");
  // nosuch::thing is a library's call; so is rows::parse, which the design's rows does not offer (a library's namespace
  // may share a box's name); tasks::rows::gather resolves
  EXPECT_EQ(model.findings().size(), 2u);
}

}  // namespace
