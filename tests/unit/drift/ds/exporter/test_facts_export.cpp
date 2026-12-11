#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <utility>

#include "drift/core/facts/FactBase.hpp"
#include "drift/ds/export/FactsExport.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::core::facts::FactBase;
using drift::core::facts::FieldClass;

/// One entity, one relation to a name declared nowhere and one finding about no entity, written into a fact base
/// (REQ-01307-1).
class TestFactsExport : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  FactBase facts;

  void SetUp() override {
    drift::ds::model::Entity e;
    e.kind = drift::ds::model::Kind::Class;
    e.id = "p@m::A";
    e.name = "A";
    e.scope = "p@m";
    e.fields["title"] = "t";
    e.flags = {"abstract", "dataclass"};
    e.location = {"a.ds", 3, 5};
    model.declare(e);
    model.relate({"uses", "p@m::A", "p@m::B", {"a.ds", 4, 1}, "*"});
    model.report({"W-REF-UNDECLARED", drift::ds::model::Severity::warning, "B is declared nowhere", {"a.ds", 4, 1}});
    drift::ds::exporter::FactsExport(metamodel).fill(model, {"a"}, facts);
  }
};

TEST_F(TestFactsExport, AnEntityItsOwnFieldsAndARelationToNoEntity) {
  ASSERT_TRUE(facts.sealed());
  ASSERT_EQ(facts.entities(), 1u);
  const std::uint32_t a = facts.entityOf("p@m::A");
  EXPECT_EQ(facts.parentKey(a), "p@m");
  EXPECT_EQ(facts.parentOf(a), FactBase::none());  // its scope is no entity here
  EXPECT_EQ(facts.valueOf(a, "@name"), std::string_view("A"));
  EXPECT_EQ(facts.valueOf(a, "@flags"), std::string_view("abstract,dataclass"));
  EXPECT_EQ(facts.valueOf(a, "@location"), std::string_view("a.ds:3:5"));
  EXPECT_FALSE(facts.valueOf(a, "@expected").has_value());
  EXPECT_EQ(facts.valueOf(a, "title"), std::string_view("t"));
  ASSERT_EQ(metamodel.fieldOf(drift::ds::model::Kind::Class, "title"), nullptr);
  EXPECT_EQ(facts.classOf(facts.fieldNamed("class", "title")), FieldClass::Semantic);  // one no kind declares
  ASSERT_EQ(facts.relations(), 1u);
  EXPECT_EQ(facts.to(0), "p@m::B");
  EXPECT_EQ(facts.qualifier(0), "*");
  EXPECT_EQ(facts.incoming(facts.relationKindNamed("uses"), "p@m::B").size(), 1u);
}

TEST_F(TestFactsExport, AFindingAboutNoEntityBindsNoKey) {
  ASSERT_EQ(facts.findings(), 1u);
  EXPECT_EQ(facts.code(0), "W-REF-UNDECLARED");
  EXPECT_EQ(facts.severity(0), "warning");
  EXPECT_EQ(facts.place(0), "a.ds:4:1");
  EXPECT_TRUE(facts.boundKeys(0).empty());
  EXPECT_EQ(facts.frame().tool, "driftspec");
}

/// The entities in the order written: by file, line and column, what was written nowhere last; one entity's file name is
/// ranked once, so two in one file compare by place (DS-1056).
class TestFactsExportOrder : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void declare(const std::string& id, drift::core::finding::Location at) {
    drift::ds::model::Entity e;
    e.kind = drift::ds::model::Kind::Class;
    e.id = id;
    e.name = id;
    e.location = std::move(at);
    model.declare(e);
  }
};

TEST_F(TestFactsExportOrder, EntitiesComeByFileThenPlaceAndWhatIsWrittenNowhereLast) {
  declare("A", {});  // first by id, written nowhere
  declare("B", {"b.ds", 1, 1});
  declare("C", {"a.ds", 9, 1});
  declare("D", {"a.ds", 2, 7});
  declare("E", {"a.ds", 2, 3});
  FactBase facts;
  drift::ds::exporter::FactsExport(metamodel).fill(model, {"x"}, facts);
  ASSERT_EQ(facts.entities(), 5u);
  std::string order;
  for (std::uint32_t row = 0; row < facts.entities(); ++row) order += facts.key(row);
  EXPECT_EQ(order, "EDCBA");
}

}  // namespace
