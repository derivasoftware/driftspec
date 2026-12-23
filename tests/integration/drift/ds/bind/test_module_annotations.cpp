#include <gtest/gtest.h>

#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// A module answers to its requirements as a package does (REQ-00017-2, DS-82): the metamodel
/// let a module require, and the grammar now lets one write it.
class TestModuleAnnotations : public ::testing::Test {};

// @verifies VER-00014-2
TEST_F(TestModuleAnnotations, AModuleAnswersToTheRequirementItsBodyNames) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("m.ds",
                                     "package p {\n"
                                     "  requirement REQ-00001-1: The store shall keep the stock\n"
                                     "  module store {\n"
                                     "    @requirement REQ-00001-1\n"
                                     "    class Stock { }\n"
                                     "  }\n"
                                     "}\n");
  ASSERT_FALSE(file.hasSyntaxErrors);
  binder.bind(file);
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  bool required = false;
  for (const auto& r : model.index().all()) required |= r.kind == "satisfies" && r.from == "p@store" && r.to == "REQ-00001-1";
  EXPECT_TRUE(required);
  EXPECT_TRUE(model.findings().empty()) << model.findings().front().code;
}

}  // namespace
