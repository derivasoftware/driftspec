// @verifies VER-00043-2
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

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

/// Nested packages: the HLD nests with the conventions of every other entity (tests/corpus/packages).
class TestPackages : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/packages")) {
      EXPECT_FALSE(f.hasSyntaxErrors) << f.path;
      binder.bind(f);
    }
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  bool related(const std::string& kind, const std::string& from, const std::string& to) const {
    for (const auto& r : model.index().all())
      if (r.kind == kind && r.from == from && r.to == to) return true;
    return false;
  }

  bool reported(const std::string& code, const std::string& fragment) const {
    for (const auto& f : model.findings())
      if (f.code == code && f.message.find(fragment) != std::string::npos) return true;
    return false;
  }
};

// @verifies VER-00012-1
// @verifies VER-00049-1
TEST_F(TestPackages, EveryPackageLevelAddsItsNameWithAt) {
  const auto* core = model.find("app@core");
  ASSERT_NE(core, nullptr);
  EXPECT_EQ(core->kind, drift::ds::model::Kind::Package);
  EXPECT_EQ(core->scope, "app@");
  const auto* entity = model.find("app@core@model::Entity");
  ASSERT_NE(entity, nullptr);
  EXPECT_EQ(entity->scope, "app@core@model");
  EXPECT_TRUE(related("contains", "app", "app@core"));
  EXPECT_TRUE(related("contains", "app@core", "app@core@model"));
}

// @verifies VER-00012-1
// @verifies VER-00050-1
TEST_F(TestPackages, TheFlatFormIsTheSameIdentityAsNesting) {
  const auto* render = model.find("app@render");
  ASSERT_NE(render, nullptr);
  EXPECT_EQ(render->scope, "app@");
  EXPECT_TRUE(related("contains", "app", "app@render"));                                 // reopened by path: the outer package contains it
  EXPECT_TRUE(related("owns", "app@render@svg::Svg::model", "app@core@model::Entity"));  // resolved across packages
  EXPECT_TRUE(related("owns", "app@render@svg::Svg::cache", "app@core@model::Entity"));  // std::map passes ownership to its value
}

// @verifies VER-00012-1
TEST_F(TestPackages, AnOuterPackageNobodyDeclaresIsExpected) {
  const auto* missing = model.find("app@missing");
  ASSERT_NE(missing, nullptr);
  EXPECT_TRUE(missing->expected);
  EXPECT_TRUE(reported("W-REF-UNDECLARED", "app@missing"));
  EXPECT_TRUE(related("contains", "app@missing", "app@missing@deep"));
}

// @verifies VER-00014-2
TEST_F(TestPackages, ABoxRealisesRequirementsLikeAClass) {
  EXPECT_TRUE(related("satisfies", "app@core", "SREQ-00001-1"));  // @requirement in the package body
}

// @verifies VER-00045-1
TEST_F(TestPackages, AModifierIsAWordOnlyInFrontOfAName) {
  const auto* flag = model.find("app@render@svg::Svg::abstract");
  ASSERT_NE(flag, nullptr);  // an attribute named abstract
  EXPECT_EQ(flag->kind, drift::ds::model::Kind::Attribute);
  EXPECT_FALSE(flag->has("abstract"));
  const auto* run = model.find("app@render@svg::Svg::run");
  ASSERT_NE(run, nullptr);
  EXPECT_TRUE(run->has("static"));  // the same word, modifying
}

// @verifies VER-00018-3
TEST_F(TestPackages, ANameNobodyDesignsIsTextAndSaysNothing) {
  // what lives outside the design is not declared: a name nobody designs relates nothing and is no finding (DS-18)
  for (const char* member : {"node", "dup", "ends", "span"}) {
    const std::string id = std::string("app@render@svg::Svg::") + member;
    for (const auto& r : model.index().from(id)) ADD_FAILURE() << id << " " << r.kind << " " << r.to;
  }
  for (const char* name : {"TSNode", "Dup", "pair", "tuple"}) {
    EXPECT_FALSE(reported("W-REF-UNDECLARED", name)) << name;
    EXPECT_FALSE(reported("E-REF-AMBIGUOUS", name)) << name;
  }
  EXPECT_EQ(model.find("app@render@svg::Svg::ends")->field("type"), "std::pair<int, int>");  // the text as written
}

// @verifies VER-00026-1
TEST_F(TestPackages, AnEnumRealisesRequirementsLikeAClass) {
  EXPECT_TRUE(related("satisfies", "app@render@svg::Mode", "SREQ-00001-1"));
  EXPECT_EQ(model.find("app@render@svg::Mode")->fields.at("values"), "Fast, Slow");
}

TEST_F(TestPackages, AnExtensionAddsRelationsWithoutRedefining) {
  EXPECT_EQ(model.find("REQ-00002-1")->fields.at("title"), "The render shall draw the model");  // defined once, in packages.ds
  EXPECT_TRUE(related("refines", "REQ-00002-1", "SREQ-00001-1"));                               // wired in wiring.ds
  EXPECT_TRUE(related("satisfies", "app@render@svg::Svg", "REQ-00002-1"));
  EXPECT_FALSE(reported("E-DUPLICATE-IDENTITY", "REQ-00002-1"));
  EXPECT_FALSE(reported("E-DUPLICATE-IDENTITY", "Svg"));
  EXPECT_FALSE(model.find("app@render@svg::Svg")->expected);
}

TEST_F(TestPackages, AnExtensionOfNothingIsExpected) {
  ASSERT_NE(model.find("REQ-00099-1"), nullptr);
  EXPECT_TRUE(model.find("REQ-00099-1")->expected);
  EXPECT_TRUE(reported("W-REF-UNDECLARED", "REQ-00099-1"));
  EXPECT_TRUE(related("refines", "REQ-00099-1", "SREQ-00001-1"));  // the relation waits for the definition
}

// @verifies VER-00015-2
// @verifies VER-00050-1
TEST_F(TestPackages, LevelByPlacementThroughTheLevels) {
  EXPECT_EQ(model.find("SREQ-00001-1")->scope, "app@");      // the outermost package: system
  EXPECT_EQ(model.find("REQ-00001-1")->scope, "app@core@");  // the inner package: its own level
  EXPECT_TRUE(drift::ds::model::Scope("app@").isSystem());
  EXPECT_FALSE(drift::ds::model::Scope("app@core@").isSystem());
  EXPECT_TRUE(related("refines", "REQ-00001-1", "SREQ-00001-1"));
}

// @verifies VER-00016-1
TEST_F(TestPackages, NestedPackagesAreContainersOfTheDrawing) {
  const auto doc = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:CL_App"));
  std::map<std::string, nlohmann::json> by;
  for (const auto& n : doc["nodes"]) by[n["id"]] = n;
  ASSERT_TRUE(by.count("app@core"));
  EXPECT_EQ(by["app@core"]["kind"], "container");
  EXPECT_EQ(by["app@core"]["classifier"], "package");
  EXPECT_EQ(by["app@core"]["label"], "core");
  EXPECT_FALSE(by["app@core"].contains("parent"));  // the outermost package is the drawing itself
  EXPECT_EQ(by["app@core@model"]["parent"], "app@core");
  EXPECT_EQ(by["app@core@model"]["label"], "model");
  EXPECT_EQ(by["app@core@model::Entity"]["parent"], "app@core@model");
  EXPECT_EQ(by["app@render@svg::Svg"]["parent"], "app@render@svg");
}

}  // namespace

namespace {

/// DS-20: a class written with its requirements and no members, where no other block defines it.
drift::ds::model::Model loneClass(const drift::ds::model::Metamodel& metamodel) {
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("errors.ds",
                               "package app {\n"
                               "  requirement REQ-00001-1 {\n"
                               "    title: The app shall refuse what it does not allow\n"
                               "  }\n"
                               "  module errors {\n"
                               "    class NotAllowed {\n"
                               "      @requirement REQ-00001-1\n"
                               "    }\n"
                               "    class Store {\n"
                               "      + put(key: string)\n"
                               "    }\n"
                               "  }\n"
                               "}\n"));
  binder.bind(parser.parseText("wiring.ds",
                               "package app {\n"
                               "  module errors {\n"
                               "    class Store {\n"
                               "      @requirement REQ-00001-1\n"
                               "    }\n"
                               "  }\n"
                               "}\n"));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  return model;
}

}  // namespace

TEST(TestLoneExtension, AClassWithRequirementsAndNoMembersIsADefinitionWhenNothingElseDefinesIt) {
  const drift::ds::model::Metamodel metamodel;
  const drift::ds::model::Model model = loneClass(metamodel);
  const auto* lone = model.find("app@errors::NotAllowed");
  ASSERT_NE(lone, nullptr);
  EXPECT_FALSE(lone->expected);
  EXPECT_FALSE(lone->has("extension"));
  bool contained = false, required = false;
  for (const auto& r : model.index().all()) {
    contained |= r.kind == "contains" && r.from == "app@errors" && r.to == "app@errors::NotAllowed";
    required |= r.kind == "satisfies" && r.from == "app@errors::NotAllowed" && r.to == "REQ-00001-1";
  }
  EXPECT_TRUE(contained);
  EXPECT_TRUE(required);
  for (const auto& f : model.findings()) EXPECT_NE(f.code, "W-REF-UNDECLARED") << f.message;
  // a block of annotations of a class defined elsewhere stays an extension: one definition, with its member
  const auto* store = model.find("app@errors::Store");
  ASSERT_NE(store, nullptr);
  EXPECT_FALSE(store->expected);
  EXPECT_NE(model.find("app@errors::Store::put"), nullptr);
}
