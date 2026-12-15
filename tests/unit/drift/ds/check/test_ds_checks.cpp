#include <gtest/gtest.h>

#include <string>

#include "drift/core/rules/RuleCode.hpp"
#include "drift/ds/check/DsChecks.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// DriftSpec's own code at each place of the rule engine that tells a finding (DS-1201 T4-0).
class TestDsChecks : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
};

TEST_F(TestDsChecks, EachPlaceTellsDriftSpecsCodeWithItsSeverity) {
  using drift::core::rules::RuleCode;
  const auto checks = drift::ds::check::DsChecks::of(metamodel);
  const std::pair<RuleCode, const char*> expected[] = {{RuleCode::Unknown, "E-RULE-UNKNOWN"},
                                                       {RuleCode::Arity, "E-RULE-ARITY"},
                                                       {RuleCode::Unsafe, "E-RULE-UNSAFE"},
                                                       {RuleCode::Unstratified, "E-RULE-UNSTRATIFIED"},
                                                       {RuleCode::Pattern, "E-RULE-PATTERN"},
                                                       {RuleCode::Reserved, "E-RULE-RESERVED"},
                                                       {RuleCode::Broken, "E-RULE-BROKEN"},
                                                       {RuleCode::BrokenWarning, "W-RULE-BROKEN"},
                                                       {RuleCode::NeverMatches, "W-RULE-NEVER-MATCHES"}};
  for (const auto& [code, id] : expected) {
    const auto finding = checks.finding(code, "r says", {}, "r");
    EXPECT_EQ(finding.code, id);
    const auto row = metamodel.finding(checks.codeOf(code), "r says", {}, "r");
    EXPECT_EQ(finding.severity.index(), row.severity.index()) << id;
    EXPECT_EQ(finding.message, row.message) << id;
  }
}

}  // namespace
