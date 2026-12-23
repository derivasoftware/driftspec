// @verifies VER-00850-1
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

/// REQ-00850-1 (DS-906): a link nobody declares names the declared name it most likely meant.
class TestDidYouMean : public ::testing::Test {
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
  static bool endsWith(const std::string& s, const std::string& end) {
    return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
  }
};

TEST_F(TestDidYouMean, AMisspeltAnnotationNamesTheArtefactMeant) {
  const auto said = undeclared(
      "package shop {\n  requirement REQ-00012-1 {\n    status: draft\n    title: The cart shall hold items\n  }\n"
      "  class Cart {\n    @requirement REQ-00021-1\n  }\n}\n");
  ASSERT_EQ(said.size(), 1u);
  EXPECT_TRUE(endsWith(said[0], ": did you mean REQ-00012-1?")) << said[0];
}

TEST_F(TestDidYouMean, AMisspeltSubjectNamesTheMethodMeant) {
  const auto said = undeclared(
      "package shop {\n  module store {\n    class Cart {\n      + checkout() -> bool\n    }\n"
      "    sequence Cart::chekout {\n      return true\n    }\n  }\n}\n");
  ASSERT_EQ(said.size(), 1u);
  EXPECT_TRUE(endsWith(said[0], ": did you mean Cart::checkout?")) << said[0];
}

TEST_F(TestDidYouMean, AnIdOneDigitOffIsNotToldTheOtherArtefact) {
  const auto said = undeclared(
      "package shop {\n  requirement REQ-00098-1 {\n    status: draft\n    title: The cart shall hold items\n  }\n"
      "  class Cart {\n    @requirement REQ-00099-1\n  }\n}\n");
  ASSERT_EQ(said.size(), 1u);
  EXPECT_EQ(said[0].find("did you mean"), std::string::npos) << said[0];
}

TEST_F(TestDidYouMean, ANameWithNothingNearIsSaidAsBefore) {
  const auto said = undeclared("package shop {\n  class Cart {\n    @requirement REQ-00099-1\n  }\n}\n");
  ASSERT_EQ(said.size(), 1u);
  EXPECT_EQ(said[0].find("did you mean"), std::string::npos) << said[0];
}

}  // namespace
