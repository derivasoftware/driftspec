// The facts read from the model and from driftcore's rules::Facts over the fact base FactsExport fills: the same
// answers, every member the rules read, over every workspace of the repository (DS-1201 T3, CST-01666-1); and the
// rules find the same with either (until DS-1210 removes the switch).
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Evaluator.hpp"
#include "drift/ds/check/Facts.hpp"
#include "drift/ds/check/Resolver.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using drift::ds::check::Facts;
using Names = std::vector<std::string>;

/// A workspace of the repository, read and checked as ds check reads it, its rules not yet decided.
std::unique_ptr<drift::ds::model::Model> checked(const drift::ds::model::Metamodel& metamodel, const std::string& dir) {
  auto model = std::make_unique<drift::ds::model::Model>(metamodel);
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(*model, metamodel);
  for (const auto& f : parser.parseDirectory(dir)) binder.bind(f);
  drift::ds::check::CheckerFactory::make(*model, metamodel)->run(binder.notes());
  return model;
}

/// Every workspace the identity run reads that a test may read from the source tree: the design, the examples and
/// every workspace of tests/identity and tests/corpus.
std::vector<std::string> workspaces() {
  const std::string root = DRIFTSPEC_SOURCE_DIR;
  std::vector<std::string> out{root + "/design", root + "/examples/hola", root + "/examples/shop", root + "/examples/states"};
  for (const char* parent : {"/tests/identity", "/tests/corpus"}) {
    std::vector<std::string> dirs;
    for (const auto& entry : std::filesystem::directory_iterator(root + parent))
      if (entry.is_directory() && entry.path().filename().string().rfind("__", 0) != 0) dirs.push_back(entry.path().string());
    std::sort(dirs.begin(), dirs.end());
    out.insert(out.end(), dirs.begin(), dirs.end());
  }
  return out;
}

Names texts(const std::vector<const std::string*>& names) {
  Names out;
  for (const std::string* n : names) out.push_back(*n);
  return out;
}

/// What the facts answer, every member the rules read, asked of each name, each kind, each relation and each box.
class Answers {
 public:
  Answers(const Facts& facts, const drift::ds::model::Model& model, const drift::ds::model::Metamodel& metamodel)
      : facts_(facts), model_(model), metamodel_(metamodel) {}

  std::vector<std::string> all() {
    for (const auto& k : metamodel_.kinds()) kinds_.push_back(metamodel_.nameOf(k.kind));
    std::set<std::string> relations{"contains", "calls"};
    std::set<std::string> names;
    for (const auto& e : model_.entities()) names.insert(e.first);
    model_.index().visitAll([&](const drift::ds::model::Relation& r) {
      relations.insert(r.kind);
      names.insert(r.from);
      names.insert(r.to);
    });
    for (const std::string& k : kinds_) say("ofKind " + k, texts(facts_.ofKind(k)));
    for (const std::string& r : relations) {
      say("pairs " + r, std::to_string(facts_.pairs(facts_.relationIndex(r))));
      Names pairs;
      facts_.eachPair(facts_.relationIndex(r), [&](const std::string* a, const std::string* b) {
        pairs.push_back(*a + ">" + *b);
        return true;
      });
      say("eachPair " + r, pairs);
    }
    std::set<std::string> boxes;
    for (const std::string& n : names) {
      say("placeOf " + n, facts_.placeOf(&n) ? "kept" : "none");
      const std::string* up = facts_.parentOf(&n);
      say("parentOf " + n, up ? *up : "<top>");
      if (up) boxes.insert(*up);
      Names children;
      facts_.eachChild(&n, [&](const std::string* c) {
        children.push_back(*c);
        return true;
      });
      say("eachChild " + n, children);
      say("heldCount " + n, std::to_string(facts_.heldCount(&n)));
      for (const std::string& r : relations) {
        Names to, from;
        facts_.eachTarget(facts_.relationIndex(r), &n, [&](const std::string* t) {
          to.push_back(*t);
          return true;
        });
        facts_.eachSource(facts_.relationIndex(r), &n, [&](const std::string* s) {
          from.push_back(*s);
          return true;
        });
        say("eachTarget " + r + " " + n, to);
        say("eachSource " + r + " " + n, from);
      }
    }
    for (const auto& [id, e] : model_.entities()) {
      for (const std::string& k : kinds_) say("isOfKind " + id + " " + k, facts_.isOfKind(id, k) ? "1" : "0");
      Names fields{"name", "id"};
      for (const auto& f : e.fields) fields.push_back(f.first);
      for (const std::string& f : fields) say("fieldOf " + id + " " + f, facts_.fieldOf(id, f));
      for (const char* p : {"name", "id", "kind"}) say("propertyOf " + id + " " + p, facts_.propertyOf(id, p));
      Names flags = e.flags;
      flags.push_back("abstract");
      for (const std::string& f : flags) say("flagged " + id + " " + f, facts_.flagged(id, f) ? "1" : "0");
      say("declared " + id, facts_.declared(id) ? "1" : "0");
      say("scopeOf " + id, facts_.scopeOf(id));
      for (const auto& [param, arg] : facts_.argsTo(id)) say("argsTo " + id, param + "=" + arg);
      for (const std::string& b : boxes) say("contains " + b + " " + id, facts_.contains(b, id) ? "1" : "0");
      for (const auto& f : e.fields) say("written " + f.first + " " + f.second, facts_.written(f.first, f.second) ? "1" : "0");
    }
    for (const std::string& k : kinds_)
      for (const std::string& b : boxes) say("ofKindIn " + k + " " + b, texts(facts_.ofKindIn(k, b)));
    for (const std::string& f : facts_.writtenFields()) say("written " + f, facts_.written(f) ? "1" : "0");
    return std::move(out_);
  }

 private:
  void say(const std::string& asked, const std::string& answer) { out_.push_back(asked + " -> " + answer); }
  void say(const std::string& asked, const Names& answer) {
    std::string joined;
    for (const std::string& a : answer) joined += a + "|";
    say(asked, joined);
  }

  const Facts& facts_;
  const drift::ds::model::Model& model_;
  const drift::ds::model::Metamodel& metamodel_;
  Names kinds_;
  std::vector<std::string> out_;
};

/// Every answer of the facts read from the model is the one the core's facts give over what FactsExport filled, on
/// every workspace of the repository: the switch DS-1210 removes changes nothing the rules read (CST-01666-1).
TEST(TestFactsParity, EveryAnswerIsTheSameReadFromTheModelOrFromTheCoresFacts) {
  const drift::ds::model::Metamodel metamodel;
  std::size_t asked = 0;
  for (const std::string& dir : workspaces()) {
    const auto model = checked(metamodel, dir);
    Facts fromModel(*model, metamodel, drift::ds::check::FactsSource::Model);
    Facts fromCore(*model, metamodel, drift::ds::check::FactsSource::Core);
    fromModel.index();
    fromCore.index();
    const auto expected = Answers(fromModel, *model, metamodel).all();
    const auto actual = Answers(fromCore, *model, metamodel).all();
    ASSERT_EQ(expected.size(), actual.size()) << dir;
    for (std::size_t i = 0; i < expected.size(); ++i) ASSERT_EQ(expected[i], actual[i]) << dir;
    asked += expected.size();
  }
  RecordProperty("answers", std::to_string(asked));
}

/// The rules of DriftSpec's own design find the same, each finding with its code, subject and message, whether the
/// facts are read from the model or from the core's (DS_CHECK_FACTS=core).
TEST(TestFactsParity, TheRulesOfDriftspecsDesignFindTheSameOverTheCoresFacts) {
  const drift::ds::model::Metamodel metamodel;
  const auto findings = [&](const char* source) {
    ::setenv("DS_CHECK_FACTS", source, 1);
    const auto model = checked(metamodel, std::string(DRIFTSPEC_SOURCE_DIR) + "/design");
    const drift::ds::check::Resolver resolver(*model);
    Names out;
    for (const auto& f : drift::ds::check::Evaluator(*model, metamodel, resolver, true).run())
      out.push_back(f.code + " " + f.subject + " " + f.message);
    ::unsetenv("DS_CHECK_FACTS");
    return out;
  };
  const Names fromModel = findings("model");
  EXPECT_FALSE(fromModel.empty());  // the design's rules break somewhere: there is something to compare
  EXPECT_EQ(findings("core"), fromModel);
}

}  // namespace
