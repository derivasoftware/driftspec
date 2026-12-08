#include <gtest/gtest.h>

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/ArtefactChecks.hpp"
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
