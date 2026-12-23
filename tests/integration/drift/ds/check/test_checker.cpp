#include <gtest/gtest.h>

#include <map>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

class TestChecker : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  std::map<std::string, int> loadExamples() {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/diag")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    std::map<std::string, int> byCode;
    for (const auto& f : model.findings()) ++byCode[f.code];
    return byCode;
  }
};

// @verifies VER-00041-2
TEST_F(TestChecker, UndeclaredReferencesBecomeExpectedNodesReportedOnce) {
  const auto byCode = loadExamples();
  // the subject of a behaviour nobody declares is a link that waits: an expected node, said once
  const drift::ds::model::Entity* subject = model.find("ds@lsp::SendOnce");
  ASSERT_NE(subject, nullptr);
  EXPECT_TRUE(subject->expected);
  EXPECT_EQ(byCode.at("W-REF-UNDECLARED"), 1);
  // a base, a type or a participant nobody designs is text: no expected node, no finding (DS-18)
  for (const char* id : {"ds@lsp::AbstractClass", "ds@lsp::Vector", "ds@lsp::LspServer"}) EXPECT_EQ(model.find(id), nullptr) << id;
}

// @verifies VER-00031-1
TEST_F(TestChecker, AStateEventMustBeAnOperationOfItsEntity) {
  const auto byCode = loadExamples();
  EXPECT_EQ(byCode.at("W-EVENT-UNDECLARED"), 1);  // `open` is not an operation of lsp::LspClient
}

// @verifies VER-00029-2
TEST_F(TestChecker, MessagesToExpectedTypesAreNotReportedTwice) {
  const auto byCode = loadExamples();
  EXPECT_EQ(byCode.count("W-MSG-UNDECLARED"), 0u);  // LspServer::receive waits for LspServer
}

// @verifies VER-00017-2
TEST_F(TestChecker, ResolvesInnermostScopeFirst) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("t.ds", "package p { module a { class X { } module b { class Y : X { } } } }"));
  drift::ds::check::Context context(model, metamodel);
  const auto checkSteps = drift::ds::check::StepFactory::of(context);
  drift::ds::check::Checker checker(context, checkSteps);
  checker.run(binder.notes());
  EXPECT_EQ(checker.resolver().resolve("X", "p@a::b"), "p@a::X");
  EXPECT_EQ(model.findings().size(), 0u);
}

}  // namespace
