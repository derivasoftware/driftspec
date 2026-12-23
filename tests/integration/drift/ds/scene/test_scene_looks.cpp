// @verifies VER-01755-1
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/core/scene/StyleSheet.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/scene/Scene.hpp"
#include "drift/ds/scene/SceneLooks.hpp"
#include "drift/ds/scene/SceneWords.hpp"

namespace {

using drift::core::scene::SceneDocument;
using drift::core::scene::StyleLayer;
using drift::core::scene::StyleSheet;
using drift::core::scene::StyleSource;
using drift::ds::scene::SceneLooks;
using drift::ds::scene::SceneWords;

/// ds's domain says how its instances are drawn (DS-1353): the drawn blocks of domains/driftspec, generated as
/// SceneLooks, are the first sources of ds's tool layer, one per block at its file and line (REQ-01755-1), and ds's own
/// layer after them names no kind of the domain (REQ-01750-2).
class TestSceneLooks : public ::testing::Test {
 protected:
  static SceneDocument sceneOf(const std::string& text) {
    const drift::ds::model::Metamodel metamodel;
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("m.ds", text);
    EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    return drift::ds::scene::Scene(model, metamodel).build();
  }

  static std::set<std::string> declared() {
    const drift::ds::model::Metamodel metamodel;
    const SceneDocument d = SceneWords::declared(metamodel);
    std::set<std::string> out;
    for (const auto& k : d.kinds) out.insert(k.name);
    for (const auto& t : d.tags) out.insert(t.name);
    return out;
  }

  /// The kinds a layer's rules name, by their kind clauses.
  static std::set<std::string> kindsNamed(const std::vector<StyleSource>& sources) {
    std::set<std::string> out;
    const StyleSheet sheet(sources);  // kept: rules() is a reference into it
    for (const auto& r : sheet.rules())
      for (const auto& c : r.clauses)
        if (c.key == "kind") out.insert(c.values.begin(), c.values.end());
    return out;
  }

  const std::string design = R"(package shop {
  requirement REQ-00001-1: The shop shall sell
  module core {
    class Cart {
      @requirement REQ-00001-1
      + n: int
    }
  }
}
style {
  kind requirement: bold
}
)";
};

/// The domain's looks come first among the scene's styles, as generated, then ds's own layer, then the design's style
/// blocks (REQ-01755-1).
TEST_F(TestSceneLooks, TheDomainsLooksAreTheToolLayerFirst) {
  const SceneDocument doc = sceneOf(design);
  const auto looks = SceneLooks::domain();
  ASSERT_EQ(doc.styles.size(), looks.size() + 2);
  for (size_t i = 0; i < looks.size(); ++i) {
    EXPECT_EQ(doc.styles[i].layer, StyleLayer::Tool);
    EXPECT_EQ(doc.styles[i].file, looks[i].file);
    EXPECT_EQ(doc.styles[i].line, looks[i].line);
    EXPECT_EQ(doc.styles[i].text, looks[i].text);
  }
  EXPECT_EQ(doc.styles[looks.size()].layer, StyleLayer::Tool);
  EXPECT_EQ(doc.styles[looks.size()].text, SceneWords::style());
  EXPECT_EQ(doc.styles.back().layer, StyleLayer::Design);
}

/// Each source is one drawn block of domains/driftspec, at its file and line, one rule each; a requirement's is the
/// block of artefacts/requirement.dd (REQ-01755-1).
TEST_F(TestSceneLooks, EachSourceIsADrawnBlockOfTheDomain) {
  const auto looks = SceneLooks::domain();
  ASSERT_EQ(looks.size(), 8u);
  std::map<std::string, const StyleSource*> by;
  for (const auto& s : looks) {
    EXPECT_EQ(s.layer, StyleLayer::Tool);
    EXPECT_EQ(s.file.rfind("domains/driftspec/", 0), 0u) << s.file;
    EXPECT_GT(s.line, 0);
    EXPECT_EQ(StyleSheet({s}).rules().size(), 1u) << s.text;
    by[s.file] = &s;
  }
  ASSERT_TRUE(by.count("domains/driftspec/artefacts/requirement.dd"));
  EXPECT_EQ(by.at("domains/driftspec/artefacts/requirement.dd")->text, "kind requirement: letter R, chip REQ, accent hue-7\n");
}

/// The generated layer reads with no problem against the words ds declares: a word ds does not declare, or a property
/// driftcore does not read, would fail here and not on anyone's page (REQ-01755-1).
TEST_F(TestSceneLooks, TheGeneratedLayerHasNoProblem) {
  const StyleSheet sheet(SceneLooks::domain(), declared());
  for (const auto& p : sheet.problems()) ADD_FAILURE() << p.file << ":" << p.line << ": " << p.message;
  EXPECT_EQ(sheet.rules().size(), SceneLooks::domain().size());
}

/// ds's own layer names no kind the domain's looks name: each word's default look has one source (REQ-01750-2).
// @verifies VER-01750-2
TEST_F(TestSceneLooks, DsOwnLayerNamesNoKindOfTheDomain) {
  const auto domain = kindsNamed(SceneLooks::domain());
  const auto own = kindsNamed({{StyleLayer::Tool, "", 1, SceneWords::style()}});
  EXPECT_FALSE(own.empty());
  for (const auto& k : own) EXPECT_EQ(domain.count(k), 0u) << k << " is the domain's";
}

/// A requirement, a constraint, a verification and a use case take the look the domain says, no longer any type's:
/// in the scene's sheet, read as driftcore reads it, the last rule that names each kind sets its letter, chip and
/// accent (REQ-01755-1). The rows of the viewer's trace panel draw from the kind's look once driftcore gives them one;
/// ds hands it here.
TEST_F(TestSceneLooks, AnArtefactIsDrawnAsTheDomainSays) {
  const SceneDocument doc = sceneOf(R"(package p {
  requirement REQ-00001-1: The shop shall sell
  constraint CST-00001-1 {
    category: design
    title: Every class shall be tidy
  }
}
)");
  const StyleSheet sheet(doc.styles, declared());
  EXPECT_TRUE(sheet.problems().empty());
  std::vector<const drift::core::scene::StyleRule*> ordered;
  for (const auto& r : sheet.rules()) ordered.push_back(&r);
  std::stable_sort(ordered.begin(), ordered.end(), [](const auto* a, const auto* b) {
    return a->layer != b->layer ? a->layer < b->layer : a->specificity < b->specificity;
  });
  const auto look = [&](const std::string& kind) {
    std::map<std::string, std::string> out;
    for (const auto* r : ordered)
      for (const auto& c : r->clauses)
        if (c.key == "kind" && std::find(c.values.begin(), c.values.end(), kind) != c.values.end())
          for (const auto& [property, value] : r->properties) out[property] = value;
    return out;
  };
  const std::map<std::string, std::vector<std::string>> drawn = {{"requirement", {"R", "REQ", "hue-7"}},
                                                                 {"constraint", {"K", "CST", "hue-7"}},
                                                                 {"verification", {"V", "VER", "hue-7"}},
                                                                 {"usecase", {"U", "UC", "hue-8"}}};
  for (const auto& [kind, l] : drawn) {
    const auto got = look(kind);
    EXPECT_EQ(got.count("letter") ? got.at("letter") : "", l[0]) << kind;
    EXPECT_EQ(got.count("chip") ? got.at("chip") : "", l[1]) << kind;
    EXPECT_EQ(got.count("accent") ? got.at("accent") : "", l[2]) << kind;
  }
}

}  // namespace
