// W-FIELD-UNKNOWN, generated from the driftspec domain's checks over every module's kinds (DS-596, DS-1106):
// FieldChecks::run over a workspace bound and checked here, as StructureCheck runs it, and what it needs to run.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Context.hpp"
#include "drift/ds/check/FieldChecks.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The messages FieldChecks::run says over a workspace written here, after the steps of the check ran.
std::vector<std::string> said(const std::string& text) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("a.ds", text);
  EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  binder.bind(file);
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());  // every derived field written
  const drift::ds::check::Context context(model, metamodel);
  std::vector<drift::core::finding::Finding> out;
  drift::ds::check::FieldChecks::run(context, out);
  std::vector<std::string> messages;
  for (const auto& f : out) messages.push_back(f.message);
  return messages;
}

}  // namespace

TEST(TestFieldChecks, AFieldItsKindDoesNotDeclareIsSaidNamingTheKindAndTheField) {
  EXPECT_EQ(said("package p {\n  module m {\n    class Cart {\n      colour: red\n    }\n  }\n}\n"),
            (std::vector<std::string>{"class p@m::Cart has a field 'colour' that a class does not declare"}));
}

TEST(TestFieldChecks, DeclaredFieldsAndTheFieldsTheStepsDeriveAreNoFinding) {
  // title and status are declared; stereotypes, language and a message's type are written by the steps, declared derived
  EXPECT_TRUE(said("package p {\n  requirement REQ-00001-1 {\n    title: t\n    status: draft\n  }\n  module m {\n"
                   "    class Cart <<entity>> {\n      + count() -> int\n    }\n    sequence Cart::count {\n"
                   "      self -> self.count()\n    }\n  }\n}\n")
                  .empty());
}

TEST(TestFieldChecks, ADiagramIsNamedByItsDiagramName) {
  EXPECT_EQ(said("diagram CL_P {\n  kind: class\n  include: p@*\n  level: module\n}\n"),
            (std::vector<std::string>{"diagram CL_P has a field 'level' that a diagram does not declare"}));
}

TEST(TestFieldChecks, ItNeedsNoStepEveryFieldAStepWritesBeingDeclared) { EXPECT_TRUE(drift::ds::check::FieldChecks::needs().empty()); }
