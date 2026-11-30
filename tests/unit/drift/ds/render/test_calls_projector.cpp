#include <gtest/gtest.h>

#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/CallsProjector.hpp"

namespace {

/// A calls diagram's body (DS-674), projected straight from inih's CALLS_ini.
class TestCallsProjector : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::render::IrDocument body;

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/inih")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    body = drift::ds::render::CallsProjector(model, metamodel).project(*model.find("diagram:CALLS_ini"));
  }

  const drift::core::render::IrNode* node(const std::string& id) const {
    for (const auto& n : body.nodes)
      if (n.id == id) return &n;
    return nullptr;
  }
};

TEST_F(TestCallsProjector, TheModuleIsAContainerAndEachFunctionABoxInIt) {
  const auto* module = node("inih@ini");
  ASSERT_NE(module, nullptr);
  EXPECT_EQ(module->kind, "container");
  const auto* parse = node("inih@ini::ini_parse");
  ASSERT_NE(parse, nullptr);
  EXPECT_EQ(parse->kind, "box");
  EXPECT_EQ(parse->classifier, "function");
  EXPECT_EQ(parse->parent, "inih@ini");
}

TEST_F(TestCallsProjector, AContractCalledThroughAParameterIsABoxByItsName) {
  const auto* handler = node("inih@ini::ini_handler");
  ASSERT_NE(handler, nullptr);
  EXPECT_EQ(handler->label, "ini_handler");
  EXPECT_TRUE(handler->sections.empty());  // nothing it calls is listed: it calls nothing
}

TEST_F(TestCallsProjector, AFunctionNobodyCallsAndThatCallsNothingIsStillDrawn) {
  ASSERT_NE(node("inih@ini::ini_reader_string"), nullptr);  // passed as an argument, never called
}

}  // namespace
