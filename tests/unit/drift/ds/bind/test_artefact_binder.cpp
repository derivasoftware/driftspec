#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/core/parse/TreeReader.hpp"
#include "drift/ds/bind/AnnotationBinder.hpp"
#include "drift/ds/bind/ArtefactBinder.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/Dispatch.hpp"
#include "drift/ds/bind/ExtensionBinder.hpp"
#include "drift/ds/bind/FieldBinder.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The binder of the process artefacts (DS-355): requirements, verifications and constraints, by their id.
class TestArtefactBinder : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::ds::bind::Notes notes;
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const drift::ds::bind::FieldBinder fields{};
  const drift::ds::bind::AnnotationBinder annotations{};
  const drift::ds::bind::ExtensionBinder extensions{annotations};
  const drift::ds::bind::ArtefactBinder artefacts{fields, annotations, extensions};
  const drift::ds::bind::Dispatch dispatch{parser.language(), {&artefacts}};

  /// Binds the artefacts written in the package of `text`, with no owner.
  void bind(const std::string& text) {
    const drift::core::parse::ParsedFile file = parser.parseText("a.ds", text);
    const drift::core::parse::TreeReader reader(file);
    const drift::ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "shop@", ""};
    ctx.children(ts_node_named_child(reader.root(), 0));
  }
  bool related(const std::string& kind, const std::string& from, const std::string& to) const {
    for (const auto& r : model.index().fromOfKind(from, kind))
      if (r.to == to) return true;
    return false;
  }
};

TEST_F(TestArtefactBinder, ItTakesRequirementsVerificationsAndConstraints) {
  EXPECT_EQ(artefacts.kinds(), (std::vector<std::string>{"requirement", "verification", "constraint"}));
}

TEST_F(TestArtefactBinder, AnArtefactIsIdentifiedByItsIdAndNestingGivesTheRelation) {
  bind(
      "package shop {\n"
      "  requirement REQ-00001-1 {\n"
      "    title: The shop shall sell\n"
      "    requirement REQ-00002-1 {\n"
      "      title: The shop shall sell twice\n"
      "    }\n"
      "    verification VER-00001-1 {\n"
      "      title: A sale is made\n"
      "    }\n"
      "  }\n"
      "  constraint CST-00001-1: Nothing is sold twice\n"
      "}\n");
  const drift::ds::model::Entity* requirement = model.find("REQ-00001-1");
  ASSERT_NE(requirement, nullptr);
  EXPECT_EQ(requirement->kind, drift::ds::model::Kind::Requirement);
  EXPECT_EQ(requirement->fields.at("title"), "The shop shall sell");
  ASSERT_NE(model.find("VER-00001-1"), nullptr);
  EXPECT_EQ(model.find("VER-00001-1")->kind, drift::ds::model::Kind::Verification);
  ASSERT_NE(model.find("CST-00001-1"), nullptr);
  EXPECT_EQ(model.find("CST-00001-1")->fields.at("title"), "Nothing is sold twice");
  EXPECT_TRUE(related("verifies", "VER-00001-1", "REQ-00001-1"));
  EXPECT_TRUE(related("refines", "REQ-00002-1", "REQ-00001-1"));
}

TEST_F(TestArtefactBinder, AnArtefactWrittenWithAnnotationsOnlyExtendsTheOneDefinedElsewhere) {
  bind(
      "package shop {\n"
      "  requirement REQ-00001-1 {\n"
      "    @refines REQ-00009-1\n"
      "  }\n"
      "}\n");
  const drift::ds::model::Entity* expected = model.find("REQ-00001-1");
  ASSERT_NE(expected, nullptr);
  EXPECT_TRUE(expected->expected);  // nobody defined it here: a definition elsewhere replaces it
  ASSERT_EQ(notes.references.size(), 1U);
  EXPECT_EQ(notes.references[0].target, "REQ-00009-1");
}

}  // namespace
