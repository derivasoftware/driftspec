#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "drift/ds/check/DsDomain.hpp"
#include "drift/ds/check/Facts.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

/// DriftSpec's language as the core's rule engine asks of it (DS-1201 T4-0): each answer the metamodel's, by name.
class TestDsDomain : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  const drift::ds::check::Facts facts{model, metamodel};
  const drift::ds::check::DsDomain domain{metamodel, facts};
};

TEST_F(TestDsDomain, KindsAreTheLanguagesByTheirNames) {
  EXPECT_TRUE(domain.isKind("class"));
  EXPECT_TRUE(domain.isKind("requirement"));
  EXPECT_FALSE(domain.isKind("klass"));
  EXPECT_TRUE(domain.isConstantKind("requirement"));
  EXPECT_TRUE(domain.isConstantKind("verification"));
  EXPECT_FALSE(domain.isConstantKind("class"));
  EXPECT_TRUE(domain.isNamespaceKind("package"));
  EXPECT_FALSE(domain.isNamespaceKind("module"));
}

TEST_F(TestDsDomain, ARelationJoinsTheKindsItsEndsName) {
  EXPECT_TRUE(domain.isRelation("refines"));
  EXPECT_FALSE(domain.isRelation("befriends"));
  EXPECT_TRUE(domain.joins("refines", "requirement", true));
  EXPECT_FALSE(domain.joins("refines", "class", true));
  EXPECT_FALSE(domain.joins("refines", "class", false));
}

TEST_F(TestDsDomain, FieldsAreWhatKindsDeclareFamiliesIncludedAndListsAreNames) {
  const auto& fields = domain.fields();
  EXPECT_NE(std::find(fields.begin(), fields.end(), "title"), fields.end());
  EXPECT_TRUE(std::none_of(fields.begin(), fields.end(), [](const std::string& f) { return f.find('*') != std::string::npos; }));
  EXPECT_TRUE(domain.declares("title"));
  EXPECT_TRUE(domain.declares("local.x"));  // local.* is a family
  EXPECT_FALSE(domain.declares("nothing"));
  EXPECT_TRUE(domain.isList("types"));
  EXPECT_FALSE(domain.isList("title"));
  EXPECT_FALSE(domain.isList("nothing"));
  EXPECT_TRUE(domain.identityShaped("REQ-00001-1"));  // an artefact's identity
  EXPECT_FALSE(domain.identityShaped("Order"));
}

TEST_F(TestDsDomain, AClosedFieldTakesItsValuesAndAnOpenOneNone) {
  const std::vector<std::string>* severity = domain.values("severity");
  ASSERT_NE(severity, nullptr);
  EXPECT_EQ(*severity, (std::vector<std::string>{"error", "warning"}));
  EXPECT_EQ(domain.values("severity"), severity);  // worked out once
  EXPECT_EQ(domain.values("title"), nullptr);
  EXPECT_EQ(domain.values("types"), nullptr);  // a list of names is no closed field
  EXPECT_EQ(domain.values("nothing"), nullptr);
  EXPECT_EQ(domain.severityField(), "severity");
  EXPECT_EQ(domain.warningValue(), "warning");
}

TEST_F(TestDsDomain, WhatLiesUnreadIsTheFactsAnswer) {
  for (const std::string name : {"p@m::A", "other@x::Y", ""}) EXPECT_EQ(domain.intoUnread(name), facts.intoUnread(name));
}

}  // namespace
