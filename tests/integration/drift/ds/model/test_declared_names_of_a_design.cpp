// @verifies VER-00731-2
#include <gtest/gtest.h>

#include <charconv>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/model/DeclaredNames.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Index.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using drift::ds::model::ArtefactName;
using drift::ds::model::DeclaredNames;
using drift::ds::model::Entity;
using drift::ds::model::Kind;
using drift::ds::model::Metamodel;
using drift::ds::model::Model;
using drift::ds::model::Scope;
using Names = std::vector<std::string>;
using Sorted = std::set<std::string>;

/// The index answers by name what a pass over the model's entities says (REQ-00730-1 to REQ-00733-1).
class TestDeclaredNamesOfADesign : public ::testing::Test {
 protected:
  const Metamodel metamodel;

  /// Of one artefact's declared revisions, the one with the highest number after its last dash (DS-972).
  static std::string highest(const Sorted& ids) {
    const auto number = [](const std::string& id) {  // the digits after the last dash, 0 when there are none
      const std::size_t dash = id.rfind('-');
      unsigned long long n = 0;
      if (dash != std::string::npos) std::from_chars(id.data() + dash + 1, id.data() + id.size(), n);
      return n;
    };
    std::string best = *ids.begin();
    for (const auto& id : ids)
      if (number(id) > number(best) || (number(id) == number(best) && id > best)) best = id;
    return best;
  }

  /// Every answer against a pass over the entities, in their order; how many answers were compared.
  static std::size_t agrees(const Model& model, const std::string& where) {
    std::map<std::string, Sorted> members, revisions;
    std::map<std::pair<std::string, std::string>, Sorted> named;
    for (const auto& [id, e] : model.entities()) {
      members[e.scope].insert(id);
      if (e.expected) continue;
      revisions[ArtefactName(id).withoutRevision().text()].insert(id);
      if (e.kind == Kind::Class || e.kind == Kind::Enum) named[{Scope(e.scope).package().text(), e.name}].insert(id);
    }
    const auto index = model.index();
    for (const auto& [scope, ids] : members) EXPECT_EQ(index.members(scope), Names(ids.begin(), ids.end())) << where << ": " << scope;
    for (const auto& [stem, ids] : revisions) EXPECT_EQ(index.revisionOf(stem), highest(ids)) << where << ": " << stem;
    for (const auto& [key, ids] : named)
      EXPECT_EQ(index.named(key.first, key.second), Names(ids.begin(), ids.end())) << where << ": " << key.first << key.second;
    // an entity only expected is a member of its scope and answers nothing else
    for (const auto& [id, e] : model.entities()) {
      if (!e.expected) continue;
      const std::string stem = ArtefactName(id).withoutRevision().text();
      EXPECT_EQ(index.revisionOf(id), revisions.count(stem) ? highest(revisions[stem]) : "") << where << ": " << id;
    }
    return members.size() + revisions.size() + named.size();
  }

  /// Every workspace: DriftSpec's own design, the examples and the corpora.
  static Names workspaces() {
    Names dirs{std::string(DRIFTSPEC_SOURCE_DIR) + "/design"};
    for (const char* root : {DRIFTSPEC_EXAMPLES_DIR, DRIFTSPEC_CORPUS_DIR})
      for (const auto& d : std::filesystem::directory_iterator(root))
        if (d.is_directory()) dirs.push_back(d.path().string());
    return dirs;
  }

  static Entity entity(Kind kind, const std::string& scope, const std::string& name, bool expected) {
    Entity e;
    e.kind = kind;
    e.scope = scope;
    e.name = name;
    e.id = Scope(scope).qualify(name).text();
    e.expected = expected;
    return e;
  }
};

// @verifies VER-00730-1
// @verifies VER-00731-2
// @verifies VER-00732-1
TEST_F(TestDeclaredNamesOfADesign, EveryWorkspaceIsAnsweredAsAPassOverItsEntities) {
  std::size_t answers = 0;
  for (const auto& dir : workspaces()) {
    Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(dir)) binder.bind(f);
    agrees(model, dir + " (bound)");
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());  // what it only expects enters here
    answers += agrees(model, dir);
  }
  EXPECT_GT(answers, 1000u);
}

// @verifies VER-00733-1
TEST_F(TestDeclaredNamesOfADesign, ADeclarationLeavesNoTraceOfWhatWasExpected) {
  Model model{metamodel};
  model.declare(entity(Kind::Class, "p@m", "A", true));
  Entity declared = entity(Kind::Class, "p@m", "A", false);
  declared.scope = "p@n";  // the same identity, found to be declared in another scope
  model.declare(declared);
  EXPECT_EQ(model.index().members("p@m"), Names{});
  EXPECT_EQ(model.index().members("p@n"), Names{"p@m::A"});
  agrees(model, "declared");
}

// @verifies VER-00730-1
TEST_F(TestDeclaredNamesOfADesign, ARenamedEntityAnswersByItsNewNames) {
  Model model{metamodel};
  model.declare(entity(Kind::Module, "p@", "m", false));
  model.declare(entity(Kind::Class, "p@m", "A", false));
  ASSERT_TRUE(model.rename("p@m", "p@n"));
  EXPECT_EQ(model.index().members("p@m"), Names{});
  EXPECT_EQ(model.index().members("p@n"), Names{"p@n::A"});
  agrees(model, "renamed");
}

// @verifies VER-00732-1
TEST_F(TestDeclaredNamesOfADesign, ABehaviourThatTakesAMembersIdentityAnswersInItsPlace) {
  Model model{metamodel};
  model.declare(entity(Kind::Class, "p@m", "A", false));
  ASSERT_EQ(model.index().named("p@", "A"), Names{"p@m::A"});
  Entity state = entity(Kind::State, "p@k", "state", false);
  state.id = "p@m::A";  // a state machine named as the class is, written for another box
  model.declare(state);
  EXPECT_EQ(model.index().members("p@m"), Names{});  // what the class answered is answered no more
  EXPECT_EQ(model.index().named("p@", "A"), Names{});
  EXPECT_EQ(model.index().members("p@k"), Names{"p@m::A"});
  EXPECT_EQ(model.index().revisionOf("p@m::A"), "p@m::A");
  agrees(model, "a behaviour in a class's place");
}

TEST_F(TestDeclaredNamesOfADesign, AnArtefactIsAnsweredByItsLastDeclaredRevision) {
  Model model{metamodel};
  for (const char* id : {"REQ-00001-1", "REQ-00001-3", "REQ-00001-2"}) model.declare(entity(Kind::Requirement, "", id, false));
  model.declare(entity(Kind::Requirement, "", "REQ-00001-9", true));  // only expected: not a declared revision
  for (const char* asked : {"REQ-00001", "REQ-00001-1", "REQ-00001-9"}) EXPECT_EQ(model.index().revisionOf(asked), "REQ-00001-3") << asked;
  EXPECT_EQ(model.index().revisionOf("REQ-00002"), "");
}

TEST_F(TestDeclaredNamesOfADesign, TheHighestRevisionAnswersByItsNumberNotItsText) {
  Model model{metamodel};
  for (const char* id : {"REQ-00001-9", "REQ-00001-10", "REQ-00001-2"}) model.declare(entity(Kind::Requirement, "", id, false));
  for (const char* asked : {"REQ-00001", "REQ-00001-9", "REQ-00001-10"})
    EXPECT_EQ(model.index().revisionOf(asked), "REQ-00001-10") << asked;
}

TEST_F(TestDeclaredNamesOfADesign, ALinkBehindResolvesToTheHighestRevision) {
  // REQ-00001-9 and -10 declared: a link to -9 is behind -10, the higher by its number though not by its text (DS-972)
  Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("a.ds",
                                     "package p {\n"
                                     "  requirement REQ-00001-9 {\n    title: Nine\n  }\n"
                                     "  requirement REQ-00001-10 {\n    title: Ten\n  }\n"
                                     "  module m {\n    class A {\n      @requirement REQ-00001-9\n    }\n  }\n"
                                     "}\n");
  ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  binder.bind(file);
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  std::string drift;
  for (const auto& f : model.findings())
    if (f.code == "W-REVISION-DRIFT") drift = f.message;
  EXPECT_NE(drift.find("declares REQ-00001-10"), std::string::npos) << drift;
  bool toTen = false;
  for (const auto& r : model.index().all()) toTen = toTen || (r.from == "p@m::A" && r.to == "REQ-00001-10");
  EXPECT_TRUE(toTen);
}

// @verifies VER-00734-1
TEST_F(TestDeclaredNamesOfADesign, EachNameIsKeptOnce) {
  for (const auto& dir : workspaces()) {
    Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(dir)) binder.bind(f);
    Sorted distinct;
    DeclaredNames names;
    for (const auto& [id, e] : model.entities()) {
      distinct.insert({id, e.scope});
      if (!e.expected) distinct.insert(ArtefactName(id).withoutRevision().text());
      if (!e.expected && (e.kind == Kind::Class || e.kind == Kind::Enum)) distinct.insert({Scope(e.scope).package().text(), e.name});
      names.enter(e);
    }
    EXPECT_EQ(names.kept(), distinct.size()) << dir;
    for (const auto& [id, e] : model.entities()) names.leave(e);
    for (const auto& [id, e] : model.entities()) names.enter(e);
    EXPECT_EQ(names.kept(), distinct.size()) << dir << ", entered again";
  }
}

// @verifies VER-00735-1
TEST_F(TestDeclaredNamesOfADesign, AnswersComeInTheOrderOfTheNames) {
  DeclaredNames forward, backward;
  std::vector<Entity> all;
  Names expected;
  for (const char* m : {"a", "b", "c", "d", "e"}) {
    all.push_back(entity(Kind::Class, std::string("p@") + m, "A", false));
    all.push_back(entity(Kind::Class, "p@z", std::string("N") + m, false));
    expected.push_back(all[all.size() - 2].id);
  }
  for (auto e = all.begin(); e != all.end(); ++e) forward.enter(*e);
  for (auto e = all.rbegin(); e != all.rend(); ++e) backward.enter(*e);
  EXPECT_EQ(forward.named("p@", "A"), expected);
  EXPECT_EQ(backward.named("p@", "A"), expected);
  const Names members{"p@z::Na", "p@z::Nb", "p@z::Nc", "p@z::Nd", "p@z::Ne"};
  EXPECT_EQ(forward.members("p@z"), members);
  EXPECT_EQ(backward.members("p@z"), members);
}

}  // namespace
