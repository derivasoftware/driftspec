// @verifies VER-00088-1
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Manual.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The manual ds embeds (REQ-00079-2) held to the language: every kind is written down with an
/// example that checks clean, and the catalogue of codes is exactly the codes the engine reports.
class TestManual : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  const drift::ds::model::Manual manual{metamodel};
  // the findings of one example read as a workspace of its own; a syntax error is one of them
  static std::vector<std::string> findingsOf(const std::string& text) {
    const drift::ds::model::Metamodel metamodel;
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const drift::core::parse::ParsedFile file = parser.parseText("example.ds", text);
    std::vector<std::string> out;
    if (file.hasSyntaxErrors) out.push_back("E-SYNTAX at " + std::to_string(file.errorLine) + ":" + std::to_string(file.errorColumn));
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    for (const auto& f : model.findings()) out.push_back(f.code + " " + f.message);
    return out;
  }

  // every finding code written in the engine's source, as a literal
  static std::set<std::string> codesInTheSource() {
    std::set<std::string> out;
    const std::regex literal("\"([EW]-[A-Z0-9-]+)\"");
    const std::regex value("Code::([EW]_[A-Z0-9_]+)");  // a finding made from its code (DS-379): E_SYNTAX is E-SYNTAX
    for (const char* root : {"/src", "/app"}) {
      for (const auto& entry : std::filesystem::recursive_directory_iterator(std::string(DRIFTSPEC_SOURCE_DIR) + root)) {
        if (!entry.is_regular_file() || entry.path().filename() == "Codes.cpp") continue;  // the catalogue itself
        std::ifstream in(entry.path());
        std::stringstream text;
        text << in.rdbuf();
        const std::string s = text.str();
        for (std::sregex_iterator it(s.begin(), s.end(), literal), end; it != end; ++it) out.insert((*it)[1]);
        for (std::sregex_iterator it(s.begin(), s.end(), value), end; it != end; ++it) {
          std::string code = (*it)[1];
          std::replace(code.begin(), code.end(), '_', '-');
          out.insert(code);
        }
      }
    }
    return out;
  }
};

TEST_F(TestManual, EveryKindIsWrittenDownAndItsExampleChecksClean) {
  for (const auto& k : metamodel.kinds()) {
    const std::string name = metamodel.nameOf(k.kind);
    EXPECT_FALSE(k.syntax.empty()) << name << " says nothing of how it is written";
    ASSERT_FALSE(k.example.empty()) << name << " has no example";
    const auto findings = findingsOf(k.example);
    EXPECT_TRUE(findings.empty()) << name << ": " << (findings.empty() ? "" : findings.front());
  }
}

// @verifies VER-00176-1
TEST_F(TestManual, EveryExampleOfAGuideChecksCleanAndOneMarkedWrongHasItsFinding) {
  ASSERT_FALSE(manual.guides().empty());
  const std::regex example("```ds( wrong)?\n([^`]*)```");
  std::size_t examples = 0;
  for (const auto& guide : manual.guides()) {
    EXPECT_EQ(guide.second.rfind("# ", 0), 0U) << guide.first << " does not start with its title";
    EXPECT_EQ(manual.page(guide.first), guide.second);
    for (std::sregex_iterator it(guide.second.begin(), guide.second.end(), example), end; it != end; ++it) {
      ++examples;
      const auto findings = findingsOf((*it)[2].str());
      if ((*it)[1].matched)
        EXPECT_FALSE(findings.empty()) << guide.first << ": an example marked wrong checks clean\n" << (*it)[2].str();
      else
        EXPECT_TRUE(findings.empty()) << guide.first << ": " << (findings.empty() ? "" : findings.front()) << "\n" << (*it)[2].str();
    }
  }
  EXPECT_GT(examples, 0U);
}

/// A hint that teaches a form teaches one the grammar parses (DS-621). Each row is a code,
/// the form as its "what to do" writes it (so the row fails when the hint changes), and that form written out, which
/// must parse. W-RULE-NO-CLAIM taught holds: and W-WALK-EMPTY a step on one line, and neither parsed.
// @verifies VER-00355-2
TEST_F(TestManual, EveryFormAHintTeachesParses) {
  struct Form {
    std::string code;
    std::vector<std::string> taught;  ///< as the hint writes it
    std::string written;              ///< a workspace that writes it out
  };
  const std::vector<Form> forms = {
      {"W-PARENT-IGNORED",
       {"write @refines <ID>"},
       "package p {\n  module m {\n    requirement REQ-00001-1 {\n      title: A shall be\n    }\n"
       "    requirement REQ-00002-1 {\n      title: B shall be\n      @refines REQ-00001-1\n    }\n  }\n}\n"},
      {"W-OPERATION-NO-BEHAVIOUR",
       {"sequence <interface>::<operation> { ... }"},
       "package p {\n  interface api {\n    operation go() -> void\n  }\n  sequence api::go { }\n}\n"},
      {"W-RULE-NO-CLAIM",
       {"holds <condition>", "never <condition>"},
       "package p {\n  module m {\n    class A {\n    }\n    rule r1 {\n      for class c in p@m\n      holds c = p@m::A\n    }\n"
       "    rule r2 {\n      for class c in p@m\n      never c = p@m::A\n    }\n  }\n}\n"},
      {"W-DEFINITION-NO-CASE",
       {"if m in c, m uses x"},
       "package p {\n  module m {\n    class A {\n      + a: B\n    }\n    class B {\n    }\n    definition depends(c, x) {\n"
       "      if m in c, m uses x\n    }\n  }\n}\n"},
      {"W-USECASE-OUTCOME-UNHANDLED",
       {"sequence <interface>::<operation> / <outcome>"},
       "package p {\n  interface api {\n    operation go() -> void\n  }\n  sequence api::go / refused { }\n}\n"},
      {"W-SCENARIO-UNDECLARED",
       {"sequence X / name"},
       "package p {\n  module m {\n    class A {\n      + run() -> void\n    }\n    sequence A::run / failed { }\n  }\n}\n"},
      {"E-RULE-PATTERN",
       {"name(c) matches \"^I[A-Z]\""},
       "package p {\n  module m {\n    rule r {\n      for class c in p@m\n      never name(c) matches \"^I[A-Z]\"\n    }\n  }\n}\n"},
      {"W-WALK-UNDECLARED",
       {"show:", "focus:", "highlight:", "at:"},
       "package p {\n  module m {\n    class A {\n    }\n  }\n}\ndiagram CL_A {\n  kind: class\n  include: p@*\n}\n"
       "diagram WALK_A {\n  kind: walkthrough\n  step First {\n    show: CL_A\n    focus: p@m::A\n    highlight: p@m::A\n"
       "    at: p@m::A\n    text: The class A.\n  }\n}\n"},
      {"W-WALK-EMPTY",
       {"step <title> { }", "show: <diagram>", "text: <a sentence>", "each on a line of its own"},
       "package p {\n  module m {\n    class A {\n    }\n  }\n}\ndiagram CL_A {\n  kind: class\n  include: p@*\n}\n"
       "diagram WALK_A {\n  kind: walkthrough\n  step First {\n    show: CL_A\n    text: The class A.\n  }\n}\n"},
  };
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  for (const auto& form : forms) {
    const auto* row = metamodel.codeOf(form.code);
    ASSERT_NE(row, nullptr) << form.code;
    for (const auto& taught : form.taught)
      EXPECT_NE(row->fix.find(taught), std::string::npos) << form.code << " no longer teaches " << taught << ": " << row->fix;
    const drift::core::parse::ParsedFile file = parser.parseText("form.ds", form.written);
    EXPECT_FALSE(file.hasSyntaxErrors) << form.code << ": what it teaches does not parse at " << file.errorLine << ":" << file.errorColumn
                                       << "\n"
                                       << form.written;
  }
}

/// Every code the documents name is one the engine reports (DS-621): the README, CONTRIBUTING and
/// every page under doc/ cite no code the catalogue lacks.
// @verifies VER-00355-2
TEST_F(TestManual, EveryCodeTheDocumentsNameIsInTheCatalogue) {
  const std::string root(DRIFTSPEC_SOURCE_DIR);
  std::vector<std::filesystem::path> documents = {root + "/README.md", root + "/CONTRIBUTING.md"};
  for (const auto& entry : std::filesystem::recursive_directory_iterator(root + "/doc"))
    if (entry.is_regular_file() && entry.path().extension() == ".md") documents.push_back(entry.path());
  const std::regex code("\\b[EW]-[A-Z0-9]+(-[A-Z0-9]+)+\\b");
  std::size_t named = 0;
  for (const auto& path : documents) {
    std::ifstream in(path);
    std::stringstream text;
    text << in.rdbuf();
    const std::string s = text.str();
    for (std::sregex_iterator it(s.begin(), s.end(), code), end; it != end; ++it) {
      ++named;
      EXPECT_NE(metamodel.codeOf(it->str()), nullptr)
          << path.filename().string() << " names " << it->str() << ", which the catalogue does not hold";
    }
  }
  EXPECT_GT(named, 0U);
}

TEST_F(TestManual, TheCatalogueHoldsExactlyTheCodesTheEngineReports) {
  std::set<std::string> catalogued;
  for (const auto& c : metamodel.codes()) {
    EXPECT_TRUE(catalogued.insert(c.code).second) << c.code << " is catalogued twice";
    // a coverage code is a W- that names something not yet written (DS-216)
    EXPECT_EQ(c.severity == drift::ds::model::Severity::error, c.code[0] == 'E') << c.code;
    EXPECT_FALSE(c.meaning.empty() || c.fix.empty()) << c.code;
  }
  for (const auto& code : codesInTheSource()) EXPECT_TRUE(catalogued.count(code)) << code << " is reported but not in the manual";
  const auto reported = codesInTheSource();
  for (const auto& code : catalogued) EXPECT_TRUE(reported.count(code)) << code << " is in the manual but nothing reports it";
}

TEST_F(TestManual, EveryTopicHasAPageAndAnUnknownOneHasNone) {
  const std::string index = manual.page("");
  for (const auto& c : manual.commands()) EXPECT_NE(index.find(c.does), std::string::npos) << c.name;
  for (const auto& topic : manual.topics()) EXPECT_FALSE(manual.page(topic).empty()) << topic;
  const std::string classPage = manual.page("class");
  EXPECT_NE(classPage.find("How it is written"), std::string::npos);
  EXPECT_NE(classPage.find("Example (a workspace that checks clean)"), std::string::npos);
  EXPECT_NE(manual.page("W-REF-UNDECLARED").find("What to do:"), std::string::npos);
  EXPECT_NE(manual.page("annotations").find("@requirement"), std::string::npos);
  const std::string grammar = manual.page("grammar");  // what goes inside what, from the metamodel
  EXPECT_NE(grammar.find("What goes inside what"), std::string::npos);
  EXPECT_NE(grammar.find("class         requirement, constraint, method, attribute, operator, rule, definition"), std::string::npos);
  EXPECT_NE(grammar.find("method        requirement, constraint, rule"), std::string::npos);  // as the grammar lets it (DS-121)
  EXPECT_TRUE(manual.page("weather").empty());
  for (const auto& c : manual.commands())
    if (c.name != "manual" && c.name != "skill")
      EXPECT_NE  // each that reads a workspace takes -j N (DS-855); the manual and the skill read none (DS-898)
          (c.synopsis.find("[-j N]"), std::string::npos)
          << c.name;
  for (const char* code : {"W-SCENARIO-TWICE", "W-STATE-IMPOSSIBLE", "W-DEFINITION-NO-CASE"}) {  // each says what to write
    const std::string page = manual.page(code);
    const std::size_t todo = page.find("What to do:");
    ASSERT_NE(todo, std::string::npos) << code;
    EXPECT_GT(page.size() - todo, 60U) << code;
  }
}

/// The questions ds query answers are the manual's one table (DS-436, DS-474): each with the subject it takes and what
/// it takes in words; its usage is the line the page of ds query says and ds query --help lists, so the help and the
/// query read one source.
// @verifies VER-00326-1
TEST_F(TestManual, TheQuestionsAreTheManualsOneTableAndItsUsageIsWhatTheQueryPageSays) {
  const std::vector<drift::ds::model::Question> questions = drift::ds::model::Manual::questions();
  ASSERT_EQ(questions.size(), 13u);  // walkthroughs the last (DS-471), specs before it (DS-947)
  EXPECT_EQ(questions.front().name, "diagrams");
  for (const auto& q : questions) EXPECT_FALSE(q.takes.empty()) << q.name;
  std::string usage;
  for (const auto& q : questions) usage += (usage.empty() ? "" : " · ") + q.name + (q.subject.empty() ? "" : " " + q.subject);
  EXPECT_EQ(drift::ds::model::Manual::usage(), usage);
  const drift::ds::model::CommandSpec* query = manual.commandOf("query");
  ASSERT_NE(query, nullptr);
  EXPECT_EQ(query->does, "ask the model: " + usage);
  EXPECT_NE(manual.page("commands").find("ask the model: " + usage), std::string::npos);
}

}  // namespace
