// @verifies VER-00033-1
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

/// Block 1: requirements, constraints and verifications as decided, over tests/corpus/artefacts (its `!` lines are the oracle).
class TestArtefacts : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  std::map<std::string, int> byCode;

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/artefacts")) {
      ASSERT_FALSE(f.hasSyntaxErrors) << f.path;
      binder.bind(f);
    }
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    for (const auto& f : model.findings()) ++byCode[f.code];
    for (const auto& f : model.coverage()) ++byCode[f.code];  // what is not yet written, kept apart (DS-216)
  }

  const drift::ds::model::Relation* relation(const std::string& kind, const std::string& from, const std::string& to) const {
    for (const auto& r : model.index().all()) {
      if (r.kind == kind && r.from == from && r.to == to) return &r;
    }
    return nullptr;
  }

  std::string field(const std::string& id, const std::string& key) const {
    const drift::ds::model::Entity* e = model.find(id);
    if (!e) return "<no entity " + id + ">";
    auto it = e->fields.find(key);
    return it == e->fields.end() ? "" : it->second;
  }
};

// @verifies VER-00048-1
// @verifies VER-00056-1
// @verifies VER-00130-1
// @verifies VER-00140-4
TEST_F(TestArtefacts, TheOracleFindingsAndNothingElse) {
  EXPECT_EQ(byCode["W-REQ-NO-VERIFICATION"], 1);  // SREQ-00002-1
  EXPECT_EQ(byCode["W-REVISION-DRIFT"], 1);       // REQ-00002-1 -> SREQ-00001-1
  EXPECT_EQ(byCode["E-REF-UNPINNED"], 1);         // REQ-00003-1 -> SREQ-00001
  EXPECT_EQ(byCode["W-PARENT-IGNORED"], 1);       // REQ-00003-1
  EXPECT_EQ(byCode["W-REF-UNDECLARED"], 0);       // Receipt nobody designs: a type, so text (DS-18)
  EXPECT_EQ(byCode["W-ANNOTATION-UNKNOWN"], 1);   // @requirment on Bench
  EXPECT_EQ(model.findings().size(), 4u);
  // W-REQ-NO-VERIFICATION is no finding (DS-216), nor what nothing realises or verifies (DS-429,
  // DS-430): SREQ-00001-2 and SREQ-00002-1, whose refinements are drafts or none, and CST-00002-1
  EXPECT_EQ(model.coverage().size(), 4u);
  std::map<std::string, int> covered;
  for (const auto& c : model.coverage()) ++covered[c.code];
  EXPECT_EQ(covered["W-REQ-UNREALISED"], 2);
  EXPECT_EQ(covered["W-CST-NO-VERIFICATION"], 1);
}

// @verifies VER-00032-2
// @verifies VER-00046-1
TEST_F(TestArtefacts, TheRevisionIsPartOfTheIdentityAndLinksNameIt) {
  ASSERT_NE(model.find("SREQ-00001-2"), nullptr);
  EXPECT_EQ(model.find("SREQ-00001"), nullptr);
  EXPECT_NE(relation("refines", "REQ-00001-2", "SREQ-00001-2"), nullptr);
  // a drifted link still lands on the declared revision, so the graph stays whole
  EXPECT_NE(relation("refines", "REQ-00002-1", "SREQ-00001-2"), nullptr);
  // an unpinned link creates nothing: no relation, not even an expected node
  EXPECT_EQ(relation("refines", "REQ-00003-1", "SREQ-00001-2"), nullptr);
  EXPECT_EQ(model.find("SREQ-00001"), nullptr);
}

TEST_F(TestArtefacts, LevelByPlacementAndNestingGivesTheRelation) {
  EXPECT_EQ(model.find("SREQ-00001-2")->scope, "workshop@");                // in the package: system level
  EXPECT_EQ(model.find("REQ-00001-2")->scope, "workshop@repairs");          // in a module: software level
  EXPECT_NE(relation("refines", "SREQ-00004-1", "SREQ-00001-2"), nullptr);  // requirement nested in a requirement
  EXPECT_NE(relation("verifies", "VER-00001-3", "REQ-00001-2"), nullptr);   // verification nested in a requirement
  EXPECT_NE(relation("verifies", "VER-00050-1", "SREQ-00001-2"), nullptr);  // verification elsewhere, @requirement
  EXPECT_NE(relation("about", "CST-00002-1", "workshop"), nullptr);
  EXPECT_NE(relation("satisfies", "workshop@repairs::Bench", "REQ-00001-2"), nullptr);
  EXPECT_NE(relation("constrained-by", "workshop@repairs::Bench", "CST-00002-1"), nullptr);
}

// @verifies VER-00034-1
TEST_F(TestArtefacts, FieldsAsDecided) {
  EXPECT_EQ(field("SREQ-00003-1", "title"), "The workshop shall tell the rider the price before it starts");  // one-line form
  EXPECT_EQ(field("SREQ-00003-1", "status"), "");                                                             // draft by absence
  EXPECT_EQ(field("SREQ-00001-2", "tags"), "repairs, safety");
  EXPECT_EQ(field("SREQ-00001-2", "asil"), "");  // no asil: tags are the user's
  EXPECT_EQ(field("VER-00001-3", "method"), "test");
  EXPECT_NE(field("VER-00001-3", "tests").find("test_tickets.py::"), std::string::npos);
  EXPECT_NE(field("VER-00050-1", "evidence").find("doc/reviews/"), std::string::npos);
  EXPECT_EQ(field("CST-00002-1", "category"), "architecture");
  EXPECT_EQ(field("CST-00002-1", "bok"), "BOK-00002-1, BOK-00007-1");
}

TEST_F(TestArtefacts, TheSeparateFileIsTheNormalPlace) {
  EXPECT_NE(relation("refines", "REQ-00005-1", "SREQ-00001-2"), nullptr);
  EXPECT_NE(relation("verifies", "VER-00006-1", "REQ-00005-1"), nullptr);
  EXPECT_EQ(model.find("REQ-00005-1")->scope, "workshop@repairs");
}

// a requirement another notation declares (argos's YAML) is linked by the id it is declared with: the expected node
// keeps the revision the link names, so REQ-00068-2 is not read as REQ-00068 (DS-985)
// @verifies VER-00923-1
TEST(TestArtefactsAlone, ALinkToARequirementNobodyDeclaresKeepsItsRevision) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds",
                               "package workshop {\n"
                               "  module tools {\n"
                               "    @requirement REQ-00068-2\n"
                               "    function torque(bolt: str) -> str\n"
                               "  }\n"
                               "  module yard {\n"
                               "    class Stand {\n"
                               "      @requirement REQ-00068-2\n"
                               "    }\n"
                               "  }\n"
                               "}\n"));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  const drift::ds::model::Entity* expected = model.find("REQ-00068-2");
  ASSERT_NE(expected, nullptr);
  EXPECT_TRUE(expected->expected);
  EXPECT_EQ(model.find("REQ-00068"), nullptr);
  int links = 0;
  for (const auto& r : model.index().all())
    if (r.kind == "satisfies" && r.to == "REQ-00068-2" && (r.from == "workshop@tools" || r.from == "workshop@yard::Stand")) ++links;
  EXPECT_EQ(links, 2);
  ASSERT_EQ(model.findings().size(), 1u);  // said once, by its revisioned id
  EXPECT_EQ(model.findings()[0].code, "W-REF-UNDECLARED");
  EXPECT_NE(model.findings()[0].message.find("REQ-00068-2"), std::string::npos);
}

// the revision is part of the id (REQ-00043-1) for an artefact nobody declares too: links to two of its revisions are
// two expected nodes, each said once (DS-985)
// @verifies VER-00923-1
TEST(TestArtefactsAlone, TwoRevisionsOfOneArtefactNobodyDeclaresAreTwoNodes) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds",
                               "package workshop {\n"
                               "  module tools {\n"
                               "    @requirement REQ-00068-1\n"
                               "  }\n"
                               "  module yard {\n"
                               "    @requirement REQ-00068-2\n"
                               "  }\n"
                               "}\n"));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  ASSERT_NE(model.find("REQ-00068-1"), nullptr);
  ASSERT_NE(model.find("REQ-00068-2"), nullptr);
  EXPECT_EQ(model.find("REQ-00068"), nullptr);
  ASSERT_EQ(model.findings().size(), 2u);
  for (const auto& f : model.findings()) EXPECT_EQ(f.code, "W-REF-UNDECLARED");
}

}  // namespace
