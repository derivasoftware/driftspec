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
