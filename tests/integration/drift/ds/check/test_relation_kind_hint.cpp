// @verifies VER-00072-3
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

/// An annotation of the wrong kind is told the annotation that joins the two kinds, when one does (DS-859).
class TestRelationKindHint : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  std::vector<std::string> kinds(const std::string& text) const {
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("a.ds", text));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == "E-RELATION-KIND") out.push_back(f.message);
    return out;
  }
};

TEST_F(TestRelationKindHint, AnAnnotationOfTheWrongKindIsToldTheOneThatJoinsThem) {
  const auto said = kinds(
      "package shop {\n  constraint CST-00001-1: Every price shall be kept in cents\n  module store {\n    class Cart {\n"
      "      @requirement CST-00001-1\n    }\n  }\n}\n");
  ASSERT_EQ(said.size(), 1u);
  EXPECT_EQ(said[0],
            "shop@store::Cart satisfies CST-00001-1, a constraint: the language joins satisfies only between other kinds; "
            "write @constraint CST-00001-1");
}

TEST_F(TestRelationKindHint, NoAnnotationIsToldWhenNoneJoinsThem) {
  const auto said =
      kinds("package shop {\n  module store {\n    class Money { }\n    class Cart {\n      @interface Money\n    }\n  }\n}\n");
  ASSERT_EQ(said.size(), 1u);
  EXPECT_EQ(said[0].find("; write"), std::string::npos) << said[0];
}

}  // namespace
