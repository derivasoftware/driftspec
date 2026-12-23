// @verifies VER-00764-1
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/IrExport.hpp"

namespace {

/// An operation's line in a class or interface drawing says what it may fail with, as its signature does
/// (DS-862): the drawings dropped "fails", so no drawing showed it. "fails nothing" promises nothing to draw.
class TestOperationFails : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("a.ds",
                                 "package shop {\n  interface shell {\n    kind: cli\n"
                                 "    operation buy(item: string) -> int fails SoldOut {\n      command: shop buy <item>\n"
                                 "      exit 0: default\n      exit 3: sold-out\n    }\n  }\n"
                                 "  module store {\n    class Stock {\n"
                                 "      + reserve(item: std::string) -> void fails SoldOut, Locked\n"
                                 "      + count() -> int fails nothing\n    }\n  }\n}\n"
                                 "diagram IF_Shell {\n  kind: interface\n  include: shop@shell\n}\n"
                                 "diagram CL_Store {\n  kind: class\n  include: shop@*\n}\n"));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  std::string ir(const std::string& diagram) {
    return drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + diagram);
  }
};

TEST_F(TestOperationFails, AnInterfacesOperationSaysWhatItFailsWith) {
  EXPECT_NE(ir("IF_Shell").find("buy(item: string) -> int fails SoldOut"), std::string::npos);
}

TEST_F(TestOperationFails, AMethodSaysWhatItFailsWithAndFailsNothingSaysNothing) {
  const std::string doc = ir("CL_Store");
  EXPECT_NE(doc.find("reserve(item: std::string) -> void fails SoldOut, Locked"), std::string::npos);
  EXPECT_NE(doc.find("count() -> int\""), std::string::npos);
  EXPECT_EQ(doc.find("fails nothing"), std::string::npos);
}

}  // namespace
