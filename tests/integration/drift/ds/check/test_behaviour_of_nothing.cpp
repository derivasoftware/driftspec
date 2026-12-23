// @verifies VER-00054-2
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

/// A sequence of a name nothing declares is told it is of nothing, not that a class is missing (DS-859).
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

  /// What the model holds once checked: the W-REF-UNDECLARED said, the expected entities it made, and what each
  /// sequence is the behaviour of (DS-1150).
  struct Checked {
    std::vector<std::string> said;
    std::vector<std::string> expected;
    std::vector<std::string> behaviourOf;
  };
  Checked checked(const std::string& text) const {
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("a.ds", text));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    Checked out;
    for (const auto& f : model.findings())
      if (f.code == "W-REF-UNDECLARED") out.said.push_back(f.message);
    for (const auto& [id, e] : model.entities())
      if (e.expected) out.expected.push_back(id);
    for (const auto& r : model.index().all())
      if (r.kind == "behaviour-of") out.behaviourOf.push_back(r.from + " -> " + r.to);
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

// A sequence whose path names nothing is said once, and its subject waits where the sequence is written: before
// DS-1150 the linker set it at the package root under the path as written (p@Press::Press::strike), outside
// the module, a class of a path nothing reaches.
TEST_F(TestBehaviourOfNothing, ASequenceOfAPathNothingDeclaresWaitsInItsModuleNotAtThePackageRoot) {
  const auto got = checked(
      "package p {\n  module mint {\n    class Press {\n      + strike() -> bool\n    }\n"
      "    sequence Press::Press::strike {\n      return true\n    }\n  }\n}\n");
  ASSERT_EQ(got.said.size(), 1u);
  EXPECT_NE(got.said[0].find("Press::Press::strike, which p@mint::Press::Press::strike::sequence is the "
                             "behaviour of, is declared nowhere in the workspace"),
            std::string::npos)
      << got.said[0];
  EXPECT_EQ(got.expected, std::vector<std::string>{"p@mint::Press::Press::strike"});
  EXPECT_EQ(got.behaviourOf, std::vector<std::string>{"p@mint::Press::Press::strike::sequence -> "
                                                      "p@mint::Press::Press::strike"});
}

// The hint names the method meant as the sequence's module reaches it, not the path as written again.
TEST_F(TestBehaviourOfNothing, TheHintIsThePathFromTheSequencesModule) {
  const auto got = checked(
      "package p {\n  module mint {\n    class Press {\n      + strike() -> bool\n    }\n"
      "    sequence Press::Press::strike {\n      return true\n    }\n  }\n}\n");
  ASSERT_EQ(got.said.size(), 1u);
  const std::string hint = ": did you mean Press::strike?";
  ASSERT_GE(got.said[0].size(), hint.size());
  EXPECT_EQ(got.said[0].substr(got.said[0].size() - hint.size()), hint) << got.said[0];
}

// A class in a module of its own, inside another, reached from the outer
// module by its path. It is the behaviour of that method, and nothing is said.
TEST_F(TestBehaviourOfNothing, ASequenceOfAClassInANestedModuleIsTheBehaviourOfItsMethod) {
  const auto got = checked(
      "package coins {\n  module mint {\n    module CoinPress {\n      class CoinPress {\n"
      "        + strike() -> bool\n      }\n    }\n"
      "    sequence CoinPress::CoinPress::strike {\n      return true\n    }\n  }\n}\n");
  EXPECT_TRUE(got.said.empty()) << got.said.front();
  EXPECT_TRUE(got.expected.empty()) << got.expected.front();
  ASSERT_EQ(got.behaviourOf.size(), 1u);
  EXPECT_EQ(got.behaviourOf[0],
            "coins@mint::CoinPress::CoinPress::strike::sequence -> "
            "coins@mint::CoinPress::CoinPress::strike");
}

}  // namespace
