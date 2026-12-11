// W-LANGUAGE-UNKNOWN, generated from the driftspec domain (DS-596): LanguageChecks::run over boxes bound here, before any
// fill-down, as Derivation runs it, and what it needs to run.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Context.hpp"
#include "drift/ds/check/LanguageChecks.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// What LanguageChecks::run says of the boxes written here.
std::vector<std::string> said(const std::string& text) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds", text));
  const drift::ds::check::Context context(model, metamodel);
  std::vector<drift::core::finding::Finding> out;
  drift::ds::check::LanguageChecks::run(context, out);
  std::vector<std::string> messages;
  for (const auto& f : out) messages.push_back(f.message);
  return messages;
}

}  // namespace

TEST(TestLanguageChecks, AMisspellingANameNoLanguageHasAndTwoAtOnceAreSaidAndAnyOtherNameIsNot) {
  EXPECT_EQ(said("package p {\n  language: cobl\n  module ok {\n    language: python3\n  }\n"
                 "  module up {\n    language: Go\n  }\n  module two {\n    language: go, rust\n  }\n"
                 "  module held {\n  }\n}\n"),
            (std::vector<std::string>{"p is written in 'cobl', which looks like a misspelling of cobol",
                                      "p@two says two languages (go, rust): one box, one language",
                                      "p@up is written in 'Go', which is no language's name: write it as one lowercase word, such as go, "
                                      "erlang or c++"}));
}

TEST(TestLanguageChecks, ItRunsInsideTheDerivationThatHoldsALanguageDown) {
  EXPECT_EQ(drift::ds::check::LanguageChecks::needs(), (std::vector<std::string>{"derivation"}));
}
