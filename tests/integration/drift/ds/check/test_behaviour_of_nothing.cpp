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

/// A sequence of a name nothing declares is told it is of nothing, not that a class is missing (DS-859, LANG-06).
class TestBehaviourOfNothing : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  std::vector<std::string> undeclared(const std::string& text) const {
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("a.ds", text));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == "W-REF-UNDECLARED") out.push_back(f.message);
    return out;
  }
};

TEST_F(TestBehaviourOfNothing, ASequenceOfAMisspeltMethodIsNotToldAClassIsMissing) {
  const auto said = undeclared(
      "package shop {\n  module store {\n    class Cart {\n      + checkout() -> bool\n    }\n"
      "    sequence Cart::chekout {\n      return true\n    }\n  }\n}\n");
  ASSERT_EQ(said.size(), 1u);
  EXPECT_EQ(said[0],
            "Cart::chekout, which shop@store::Cart::chekout::sequence is the behaviour of, is declared nowhere in the workspace: "
            "no class, method or function has that name: did you mean Cart::checkout?");  // the method meant (DS-906)
}

TEST_F(TestBehaviourOfNothing, AnyOtherNameNobodyDeclaresIsSaidAsBefore) {
  const auto said = undeclared("package shop {\n  module store {\n    class Cart {\n      - stock: Stock\n    }\n  }\n}\n");
  for (const auto& s : said) EXPECT_EQ(s.find("is the behaviour of"), std::string::npos) << s;
}

}  // namespace
