#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/Query.hpp"

namespace {

/// The one place that names the query (DS-397): what asks the model a question is handed an IQuery, which answers
/// as the query does.
TEST(TestQueryFactory, TheQueryIsHandedOutAsAnIQuery) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(
      parser.parseText("t.ds", "package p { module m { class A { } class B { } } }\ndiagram D {\n  kind: class\n  include: p@m::*\n}\n"));
  const auto questions = drift::ds::query::QueryFactory::of(model, metamodel);
  ASSERT_NE(questions, nullptr);
  EXPECT_NE(dynamic_cast<const drift::ds::query::Query*>(questions.get()), nullptr);
  std::vector<std::string> shown;
  for (const auto& a : questions->ask("shows", "D")) shown.push_back(a.id);
  EXPECT_EQ(shown, (std::vector<std::string>{"p@m", "p@m::A", "p@m::B"}));  // p@m::* takes the module and what is in it
  std::vector<std::string> direct;
  for (const auto& a : drift::ds::query::Query(model, metamodel).shows("D")) direct.push_back(a.id);
  EXPECT_EQ(shown, direct);
}

}  // namespace
