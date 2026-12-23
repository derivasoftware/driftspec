// @verifies VER-00003-8
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <set>

#include "drift/core/emit/JsonSink.hpp"
#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/format/DescriptionFactory.hpp"
#include "drift/ds/model/Manual.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/ModelPattern.hpp"
#include "drift/ds/query/Query.hpp"

namespace {

using drift::ds::query::Answer;

/// Questions about the model answered by identity, over the artefacts corpus (a bicycle workshop).
class TestQuery : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/artefacts")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  static bool names(const std::vector<Answer>& answers, const std::string& id, const std::string& kind = "") {
    for (const auto& a : answers)
      if (a.id == id && (kind.empty() || a.kind == kind)) return true;
    return false;
  }
};

TEST_F(TestQuery, TheDiagramsAWorkspaceDeclaresWithTheirKind) {
  const auto answers = drift::ds::query::Query(model, metamodel).ask("diagrams", "");
  EXPECT_TRUE(names(answers, "REQ_Safety", "diagram"));
  EXPECT_TRUE(names(answers, "CL_Bench", "diagram"));
  for (const auto& a : answers)
    if (a.id == "REQ_Safety") {
      EXPECT_EQ(a.detail, "requirement");
    }
}

TEST_F(TestQuery, TheEntitiesOfAScope) {
  const auto top = drift::ds::query::Query(model, metamodel).ask("entities", "");
  EXPECT_TRUE(names(top, "workshop", "package"));
  const auto package = drift::ds::query::Query(model, metamodel).ask("entities", "workshop");  // the package named plainly
  EXPECT_TRUE(names(package, "workshop@repairs", "module"));
  EXPECT_TRUE(names(package, "SREQ-00001-2", "requirement"));
  const auto module = drift::ds::query::Query(model, metamodel).ask("entities", "workshop@repairs");
  EXPECT_TRUE(names(module, "workshop@repairs::Bench", "class"));
  EXPECT_FALSE(names(module, "workshop", "package"));
}

/// An entity's detail is its title, and its note after it marked note:, so neither is read for the other (REQ-00003-2,
/// DS-255); one with neither has none.
TEST_F(TestQuery, TheEntitiesOfAScopeShowTheirTitleAndTheirNote) {
  drift::ds::model::Model noted{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(noted, metamodel);
  binder.bind(parser.parseText("a.ds",
                               "package p {\n"
                               "  requirement REQ-00001-1 {\n"
                               "    title: The tool shall do one thing\n"
                               "    note: asked twice\n"
                               "  }\n"
                               "  module m {\n"
                               "    class A {\n"
                               "      note: kept for the old format\n"
                               "    }\n"
                               "    class B {\n"
                               "    }\n"
                               "  }\n"
                               "}\n"));
  drift::ds::check::CheckerFactory::make(noted, metamodel)->run(binder.notes());
  const auto detail = [&](const std::string& scope, const std::string& id) {
    for (const auto& a : drift::ds::query::Query(noted, metamodel).ask("entities", scope))
      if (a.id == id) return a.detail;
    return std::string("(not answered)");
  };
  EXPECT_EQ(detail("p", "REQ-00001-1"), "The tool shall do one thing \u00b7 note: asked twice");
  EXPECT_EQ(detail("p@m", "p@m::A"), "note: kept for the old format");
  EXPECT_EQ(detail("p@m", "p@m::B"), "");
}

TEST_F(TestQuery, TheRelationsOfAnEntityInBothDirections) {
  const auto answers = drift::ds::query::Query(model, metamodel).ask("relations", "SREQ-00001-2");
  bool refinedBy = false, verifiedBy = false;
  for (const auto& a : answers) {
    refinedBy |= a.kind == "refines" && a.detail == "<-";
    verifiedBy |= a.kind == "verifies" && a.detail == "<-";
  }
  EXPECT_TRUE(refinedBy);
  EXPECT_TRUE(verifiedBy);
}

TEST_F(TestQuery, WhatAClassRealisesAndWhatProvesIt) {
  const auto answers = drift::ds::query::Query(model, metamodel).ask("artefacts", "workshop@repairs::Bench");
  EXPECT_TRUE(names(answers, "REQ-00001-2", "satisfies"));
  bool proof = false;
  for (const auto& a : answers) proof |= a.kind == "verified-by" && a.detail == "REQ-00001-2";
  EXPECT_TRUE(proof);
}

TEST_F(TestQuery, WhatADiagramShows) {
  const auto answers = drift::ds::query::Query(model, metamodel).ask("shows", "REQ_Safety");
  EXPECT_TRUE(names(answers, "SREQ-00001-2", "requirement"));
  EXPECT_TRUE(names(answers, "workshop@repairs::Bench", "class"));
  EXPECT_EQ(drift::ds::query::Query(model, metamodel).ask("shows", "nope").front().kind, "error");
}

TEST_F(TestQuery, TheFindingsOfAFile) {
  const auto all = drift::ds::query::Query(model, metamodel).ask("findings", "");
  const auto file = drift::ds::query::Query(model, metamodel).ask("findings", "artefacts.ds");
  EXPECT_FALSE(all.empty());
  EXPECT_EQ(all.size(), file.size());
  EXPECT_TRUE(drift::ds::query::Query(model, metamodel).ask("findings", "other.ds").empty());
}

/// A file asked as Windows writes a path, '\\' between its folders, is the file ds names with '/' (DS-917).
// @verifies VER-00280-1
TEST_F(TestQuery, AFileAskedWithBackslashesIsTheFileNamedWithSlashes) {
  const drift::ds::query::Query query(model, metamodel);
  const auto slashes = query.ask("findings", "artefacts/artefacts.ds");
  EXPECT_FALSE(slashes.empty());
  EXPECT_EQ(query.ask("findings", "artefacts\\artefacts.ds").size(), slashes.size());
  EXPECT_EQ(query.ask("coverage", "artefacts\\artefacts.ds").size(), query.ask("coverage", "artefacts/artefacts.ds").size());
}

// @verifies VER-00280-1
TEST_F(TestQuery, EachQuestionTakesTheSubjectItSaysAndAnswersAnotherKindWithAnError) {
  const drift::ds::query::Query query(model, metamodel);
  const auto refused = [&query](const std::string& question, const std::string& subject) {
    const auto answers = query.ask(question, subject);
    return answers.size() == 1 && answers.front().kind == "error" ? answers.front().id + ": " + answers.front().detail : std::string();
  };
  // a subject a question would ignore, or one of a kind it does not take: said, never an empty answer (DS-436)
  EXPECT_EQ(refused("diagrams", "workshop"), "workshop: diagrams takes no subject: ds query <workspace> diagrams");
  EXPECT_EQ(refused("coupling", "workshop"), "workshop: coupling takes no subject: ds query <workspace> coupling");
  EXPECT_EQ(refused("artefacts", "REQ-00001-2"),
            "REQ-00001-2: REQ-00001-2 is a requirement: artefacts takes a design element: what realises, satisfies or obeys an "
            "artefact; ds query <workspace> relations REQ-00001-2 says what it links");
  EXPECT_EQ(refused("failures", "workshop@repairs::Bench"),
            "workshop@repairs::Bench: workshop@repairs::Bench is a class: failures takes what a failure may escape");
  EXPECT_EQ(refused("behaviours", "VER-00050-1"), "VER-00050-1: VER-00050-1 is a verification: behaviours takes what has a behaviour");
  // a diagram is a scope now: a walkthrough declares its steps in it (DS-468); a verification declares nothing
  EXPECT_EQ(refused("entities", "VER-00050-1"),
            "VER-00050-1: VER-00050-1 is a verification: entities takes a scope: something others are declared in; with * "
            "after it (shop@*), all it holds at any depth");
  EXPECT_NE(refused("entities", "artefacts.ds"), "");  // a file is no scope: only the findings and the coverage take one
  // what each takes is answered as before
  EXPECT_EQ(refused("artefacts", "workshop@repairs::Bench"), "");
  EXPECT_EQ(refused("entities", "workshop"), "");
  EXPECT_EQ(refused("relations", "REQ-00001-2"), "");
  EXPECT_EQ(refused("findings", "artefacts.ds"), "");
  // every question says the subject it takes, and the usage lists them so
  for (const auto& q : drift::ds::query::Query::questions()) EXPECT_FALSE(q.takes.empty()) << q.name;
  EXPECT_EQ(drift::ds::query::Query::usage().rfind("diagrams · entities [scope] · relations <identity>", 0), 0u);
}

// @verifies VER-00280-1
TEST_F(TestQuery, FindingsAndCoverageTakeAFileOrAnEntityAndEverythingItHolds) {
  const drift::ds::query::Query query(model, metamodel);
  const auto codes = [&query](const std::string& question, const std::string& subject) {
    std::multiset<std::string> out;
    for (const auto& a : query.ask(question, subject)) out.insert(a.kind);
    return out;
  };
  // an identity: what lies on the entity, here the two findings written inside REQ-00003-1 (DS-436)
  EXPECT_EQ(codes("findings", "REQ-00003-1"), (std::multiset<std::string>{"E-REF-UNPINNED", "W-PARENT-IGNORED"}));
  // and on anything it holds: the package holds the requirements, so its findings include theirs
  const auto package = codes("findings", "workshop");
  EXPECT_EQ(package.count("E-REF-UNPINNED"), 1u);
  EXPECT_EQ(package.count("W-REVISION-DRIFT"), codes("findings", "REQ-00002-1").count("W-REVISION-DRIFT"));
  // the coverage of an identity: what names it, as before, and what lies on what it holds
  EXPECT_EQ(codes("coverage", "SREQ-00002-1"), (std::multiset<std::string>{"W-REQ-NO-VERIFICATION", "W-REQ-UNREALISED"}));
  EXPECT_GE(codes("coverage", "workshop").size(), codes("coverage", "SREQ-00002-1").size());
  // a file, for both
  EXPECT_EQ(codes("coverage", "artefacts.ds"), codes("coverage", ""));
  EXPECT_EQ(codes("findings", "artefacts.ds"), codes("findings", ""));
  // an identity the model does not declare is said, as for the other questions
  EXPECT_EQ(query.ask("coverage", "nope").front().kind, "error");
}

// @verifies VER-00280-1
// @verifies VER-00326-1
TEST_F(TestQuery, TheManualListsTheQuestionsAsTheQueryDoes) {
  // the one table of questions is the manual's, which the query reads (DS-436, DS-474): the usage ds query --help
  // says is the one the query answers
  const drift::ds::model::Manual manual(metamodel);
  bool found = false;
  for (const auto& c : manual.commands())
    if (c.name == "query") {
      found = true;
      EXPECT_EQ(c.does, "ask the model: " + drift::ds::query::Query::usage());
    }
  EXPECT_TRUE(found);
}

// @verifies VER-00280-1
TEST_F(TestQuery, TheEntitiesOfAPatternAreAllItTakesAtAnyDepth) {
  const drift::ds::query::Query query(model, metamodel);
  // the include syntax (DS-444): shop@* is all the package holds, at any depth, one line each
  const auto deep = query.ask("entities", "workshop@*");
  const auto level = query.ask("entities", "workshop");
  EXPECT_TRUE(names(deep, "workshop@repairs", "module"));
  EXPECT_TRUE(names(deep, "workshop@repairs::Bench", "class"));  // two levels down: not among the package's own
  EXPECT_FALSE(names(level, "workshop@repairs::Bench"));
  EXPECT_GT(deep.size(), level.size());
  // what it takes is what a diagram's include takes
  const drift::ds::query::ModelPattern pattern(model, "workshop@repairs::*");
  for (const auto& a : query.ask("entities", "workshop@repairs::*")) EXPECT_TRUE(pattern.takes(*model.find(a.id))) << a.id;
  // a pattern that takes nothing is said, as a scope the model does not declare is
  EXPECT_EQ(query.ask("entities", "nope@*").front().kind, "error");
}

TEST_F(TestQuery, AnUnknownQuestionIsAnError) {
  const auto answers = drift::ds::query::Query(model, metamodel).ask("weather", "");
  ASSERT_EQ(answers.size(), 1u);
  EXPECT_EQ(answers.front().kind, "error");
}

TEST_F(TestQuery, AnswersAsTextAndAsJson) {
  drift::core::emit::JsonSink sink(false, true);  // lent as a door lends it, checked (DS-397)
  const std::vector<Answer> answers = {{"class", "a@b::C", "x"}, {"package", "a", ""}};
  const auto text = drift::core::emit::SinkFactory::of("text", false);  // as text: the same description in the text sink (DS-399)
  drift::ds::format::DescriptionFactory::answers(answers)->describe(*text);
  EXPECT_EQ(text->result(), "class  a@b::C  x\npackage  a\n");
  drift::ds::format::DescriptionFactory::answers(answers)->describe(sink);  // as JSON: their description in the sink (DS-398)
  const auto parsed = nlohmann::json::parse(sink.result());
  EXPECT_EQ(parsed.size(), 2u);
  EXPECT_EQ(parsed[0]["id"], "a@b::C");
}

/// The same questions over ds's own design, whose behaviours cross modules.
class TestQueryOfTheDesign : public TestQuery {
 protected:
  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_SOURCE_DIR) + "/design")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }
};

// @verifies VER-00079-2
TEST_F(TestQueryOfTheDesign, CouplingAnswersWhatEachBehaviourTouchesOutsideItsModule) {
  const auto answers = drift::ds::query::Query(model, metamodel).ask("coupling", "");
  ASSERT_FALSE(answers.empty());
  for (const auto& a : answers) {
    EXPECT_TRUE(a.kind == "couples-transient" || a.kind == "couples-structural") << a.kind;
    EXPECT_NE(a.detail.find(" in "), std::string::npos) << a.detail;  // the behaviour and the module it lives in
  }
  // load asks the factory for the checker and holds it as the IChecker it is (DS-404): it names no concrete checker
  EXPECT_TRUE(names(answers, "driftspec@drift@ds::check::CheckerFactory", "couples-transient"));
  EXPECT_FALSE(names(answers, "driftspec@drift@ds::check::Checker", "couples-transient"));
}

}  // namespace

namespace {

/// DS-53: a class and its operations, one with a sequence, the class with a state machine.
drift::ds::model::Model aMachine(const drift::ds::model::Metamodel& metamodel) {
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("door.ds",
                               "package app {\n"
                               "  module shop {\n"
                               "    class Door {\n"
                               "      + open() -> none\n"
                               "      + close() -> none\n"
                               "    }\n"
                               "    sequence Door::open {\n"
                               "      -> close()\n"
                               "    }\n"
                               "    state Door {\n"
                               "      initial Shut\n"
                               "      Shut -> Open on open\n"
                               "      Open -> Shut on close\n"
                               "    }\n"
                               "  }\n"
                               "}\n"));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  return model;
}

}  // namespace

TEST(TestQueryOfAClass, TheBehavioursOfAClassAreItsMachineAndTheSequencesOfItsOperations) {
  const drift::ds::model::Metamodel metamodel;
  const drift::ds::model::Model model = aMachine(metamodel);
  const auto answers = drift::ds::query::Query(model, metamodel).ask("behaviours", "app@shop::Door");
  std::set<std::string> ids;
  for (const auto& a : answers) ids.insert(a.id);
  EXPECT_TRUE(ids.count("app@shop::Door::state"));
  EXPECT_TRUE(ids.count("app@shop::Door::open::sequence"));
  EXPECT_EQ(answers.size(), 2U);
  const auto ofMethod = drift::ds::query::Query(model, metamodel).ask("behaviours", "app@shop::Door::open");
  ASSERT_EQ(ofMethod.size(), 1U);  // a method answers its own, as before
  EXPECT_EQ(ofMethod[0].id, "app@shop::Door::open::sequence");
}
