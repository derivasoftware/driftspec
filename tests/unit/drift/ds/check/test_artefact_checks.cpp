#include <gtest/gtest.h>

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/ArtefactChecks.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Context.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// What ArtefactChecks::run finds over a workspace written here, each finding as (code, subject).
std::set<std::pair<std::string, std::string>> found(const std::string& text) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("a.ds", text);
  EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  binder.bind(file);
  const drift::ds::check::Context context(model, metamodel);
  std::vector<drift::core::finding::Finding> out;
  drift::ds::check::ArtefactChecks::run(context, out);
  std::set<std::pair<std::string, std::string>> codes;
  for (const auto& f : out) codes.insert({f.code, f.subject});
  return codes;
}

/// The cycles ArtefactChecks::run says, in order, over a workspace checked here, so each base and refines is linked.
std::vector<std::string> cycles(const std::string& text) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds", text));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  const drift::ds::check::Context context(model, metamodel);
  std::vector<drift::core::finding::Finding> out;
  drift::ds::check::ArtefactChecks::run(context, out);
  std::vector<std::string> said;
  for (const auto& f : out)
    if (f.code == "E-REFINES-CYCLE" || f.code == "E-INHERITANCE-CYCLE") said.push_back(f.code + " " + f.message);
  return said;
}

/// The subjects of `code` ArtefactChecks::run says over a workspace checked here, so each annotation is linked.
std::set<std::string> linkedSubjects(const std::string& text, const std::string& code) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("a.ds", text);
  EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  binder.bind(file);
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  const drift::ds::check::Context context(model, metamodel);
  std::vector<drift::core::finding::Finding> out;
  drift::ds::check::ArtefactChecks::run(context, out);
  std::set<std::string> said;
  for (const auto& f : out)
    if (f.code == code) said.insert(f.subject);
  return said;
}

const char* const kShop =
    "package shop {\n"
    "  requirement REQ-00001-1 {\n"
    "    status: approved\n"
    "    title: The shop shall list its items\n"
    "  }\n"
    "  requirement REQ-00002-1 {\n"
    "    status: approved\n"
    "    title: The shop shall sort its items\n"
    "    verification VER-00002-1 {\n"
    "      title: A test sorts the items\n"
    "      method: test\n"
    "    }\n"
    "  }\n"
    "  requirement REQ-00003-1 {\n"
    "    status: draft\n"
    "    title: The shop shall price its items\n"
    "    verification VER-00003-1 {\n"
    "      title: A review prices the items\n"
    "      method: review\n"
    "    }\n"
    "  }\n"
    "}\n";

}  // namespace

TEST(TestArtefactChecks, AnApprovedRequirementNothingVerifiesIsFoundAndAVerifiedOneOrADraftIsNot) {
  const auto codes = found(kShop);
  EXPECT_TRUE(codes.count({"W-REQ-NO-VERIFICATION", "REQ-00001-1"}));
  EXPECT_FALSE(codes.count({"W-REQ-NO-VERIFICATION", "REQ-00002-1"}));  // VER-00002-1 verifies it
  EXPECT_FALSE(codes.count({"W-REQ-NO-VERIFICATION", "REQ-00003-1"}));  // a draft owes nothing yet
}

TEST(TestArtefactChecks, AnApprovedConstraintNoVerificationAndNoRuleOfOneClaimChecksIsFound) {
  // DS-1108, the constraints of tests/probes/probe-cst: a verification checks one, a rule of one holds or one never
  // checks one, a draft owes nothing; a rule of two claims or none, a class writing holds:, and nothing check none
  const auto unchecked = linkedSubjects(R"(package p {
  constraint CST-00001-1 {
    status: approved
  }
  verification VER-00001-1 {
    method: review
    @constraint CST-00001-1
  }
  constraint CST-00002-1 {
    status: approved
  }
  constraint CST-00003-1 {
    status: approved
  }
  constraint CST-00004-1 {
    status: approved
  }
  constraint CST-00005-1 {
    status: approved
  }
  constraint CST-00006-1 {
    status: draft
  }
  constraint CST-00007-1 {
    status: approved
  }
  constraint CST-00008-1 {
    status: approved
  }
  module m {
    class Box {
      @constraint CST-00005-1
      holds: c.name != ""
      rule one {
        @constraint CST-00002-1
        for class c
        holds c.name != ""
      }
      rule two {
        @constraint CST-00003-1
        for class c
        holds c.name != ""
        holds c.name != "x"
      }
      rule none {
        @constraint CST-00004-1
        for class c
      }
      rule nev {
        @constraint CST-00008-1
        for class c
        never c.name = ""
      }
    }
  }
}
)",
                                        "W-CST-NO-VERIFICATION");
  EXPECT_EQ(unchecked, (std::set<std::string>{"CST-00003-1", "CST-00004-1", "CST-00005-1", "CST-00007-1"}));
}

TEST(TestArtefactChecks, AVerificationByTestThatNamesNoTestsIsFoundAndOneByReviewIsNot) {
  const auto codes = found(kShop);
  EXPECT_TRUE(codes.count({"W-VER-NO-TEST", "VER-00002-1"}));
  EXPECT_FALSE(codes.count({"W-VER-NO-TEST", "VER-00003-1"}));
  EXPECT_EQ(codes.size(), 2U);
}

TEST(TestArtefactChecks, AParentFieldOnARequirementAVerificationOrAConstraintIsSaidAndNestingIsNot) {
  // W-PARENT-IGNORED, said while binding before (DS-596): nesting or @refines gives the parent, never a field
  const auto codes = found(
      "package p {\n  requirement REQ-00001-1 {\n    title: The top\n"
      "    requirement REQ-00002-1 {\n      title: Nested\n    }\n  }\n"
      "  requirement REQ-00003-1 {\n    title: A field\n    parent: REQ-00001-1\n  }\n"
      "  verification VER-00001-1 {\n    title: A field\n    method: inspection\n    parent: REQ-00001-1\n  }\n"
      "  constraint CST-00001-1 {\n    title: A field\n    parent: REQ-00001-1\n  }\n}\n");
  std::set<std::string> parented;
  for (const auto& [code, subject] : codes)
    if (code == "W-PARENT-IGNORED") parented.insert(subject);
  EXPECT_EQ(parented, (std::set<std::string>{"REQ-00003-1", "VER-00001-1", "CST-00001-1"}));
}

TEST(TestArtefactChecks, RequirementsThatRefineEachOtherAndUseCasesThatSpecialiseEachOtherAreACycle) {
  // DS-596: E-REFINES-CYCLE and E-INHERITANCE-CYCLE of use cases, generated; a self-refines is no edge
  EXPECT_EQ(cycles("package p {\n"
                   "  requirement REQ-00001-1 {\n    title: One\n    @refines REQ-00002-1\n  }\n"
                   "  requirement REQ-00002-1 {\n    title: Two\n    @refines REQ-00001-1\n  }\n"
                   "  requirement REQ-00003-1 {\n    title: Three\n    @refines REQ-00003-1\n  }\n"
                   "  usecase UC-00001-1 : UC-00002-1 {\n    title: Buy\n  }\n"
                   "  usecase UC-00002-1 : UC-00001-1 {\n    title: Buy again\n  }\n"
                   "}\n"),
            (std::vector<std::string>{"E-REFINES-CYCLE a cycle: REQ-00001-1 refines REQ-00002-1 refines REQ-00001-1",
                                      "E-INHERITANCE-CYCLE a cycle: UC-00001-1 derives from UC-00002-1 derives from UC-00001-1"}));
}

// DS-1379: the diagnostic says `never empty(c.verified-by), count(r in c.governs where ...) = 0`; the check it comes
// from said `always not empty(...) or any(...)`. One that is found, and what is not, whatever the count.
TEST(TestArtefactChecks, AnApprovedConstraintNothingChecksOrOnlyRulesOfOtherThanOneClaimIsFound) {
  // CST-00001-1: nothing at all; CST-00002-1: a rule of two claims and one of none
  const auto unchecked = linkedSubjects(R"(package p {
  constraint CST-00001-1 {
    status: approved
  }
  constraint CST-00002-1 {
    status: approved
  }
  module m {
    class Box {
      rule both {
        @constraint CST-00002-1
        for class c
        holds c.name != ""
        holds c.name != "x"
      }
      rule none {
        @constraint CST-00002-1
        for class c
      }
    }
  }
}
)",
                                        "W-CST-NO-VERIFICATION");
  EXPECT_EQ(unchecked, (std::set<std::string>{"CST-00001-1", "CST-00002-1"}));
}

TEST(TestArtefactChecks, AConstraintVerifiedOrCheckedByOneOrMoreRulesOfOneClaimOrADraftIsNotFound) {
  // CST-00001-1: verified; CST-00002-1: two rules of one claim; CST-00003-1: one of one claim beside one of two; CST-00004-1: a draft
  const auto unchecked = linkedSubjects(R"(package p {
  constraint CST-00001-1 {
    status: approved
  }
  verification VER-00001-1 {
    method: review
    @constraint CST-00001-1
  }
  constraint CST-00002-1 {
    status: approved
  }
  constraint CST-00003-1 {
    status: approved
  }
  constraint CST-00004-1 {
    status: draft
  }
  module m {
    class Box {
      rule first {
        @constraint CST-00002-1
        for class c
        holds c.name != ""
      }
      rule second {
        @constraint CST-00002-1
        for class c
        never c.name = ""
      }
      rule good {
        @constraint CST-00003-1
        for class c
        holds c.name != ""
      }
      rule both {
        @constraint CST-00003-1
        for class c
        holds c.name != ""
        holds c.name != "x"
      }
    }
  }
}
)",
                                        "W-CST-NO-VERIFICATION");
  EXPECT_TRUE(unchecked.empty());
}
