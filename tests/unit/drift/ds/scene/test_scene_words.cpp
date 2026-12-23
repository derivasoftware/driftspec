#include <gtest/gtest.h>

#include <map>
#include <string>
#include <vector>

#include "drift/core/scene/Vocabulary.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/scene/SceneWords.hpp"

namespace {

using drift::core::scene::Role;
using drift::ds::scene::SceneWords;

/// The words ds declares to driftcore (DS-1335), read without a model.
TEST(TestSceneWords, EachRowKindHasDsNotationAndEachBoxKindItsRole) {
  const drift::ds::model::Metamodel metamodel;
  std::map<std::string, drift::core::scene::SceneKind> by;
  for (const auto& k : SceneWords::kinds(metamodel)) by[k.name] = k;
  EXPECT_EQ(by["attribute"].notation, "{vis} {name}: {type}");
  EXPECT_EQ(by["method"].notation, "{vis} {name}({params}){ → type}");
  EXPECT_EQ(by["operator"].notation, by["method"].notation);
  EXPECT_EQ(by["operation"].notation, "{name}{  ·  detail}");
  EXPECT_EQ(by["class"].notation, "");
  EXPECT_EQ(by["package"].role, Role::Container);
  EXPECT_EQ(by["deployment"].role, Role::Container);
  EXPECT_EQ(by["enum"].role, Role::Value);
  EXPECT_EQ(by["requirement"].role, Role::Type);
}

TEST(TestSceneWords, NoTagIsWrittenInALabelAndTheWordsReadAsOneVocabulary) {
  for (const auto& t : SceneWords::tags()) EXPECT_FALSE(t.shown) << t.name;
  const drift::ds::model::Metamodel metamodel;
  const auto declared = SceneWords::declared(metamodel);
  EXPECT_EQ(declared.kinds.size(), SceneWords::kinds(metamodel).size());
  EXPECT_NO_THROW(drift::core::scene::Vocabulary{declared});
}

/// The page ds declares is the one its viewer has had (REQ-00099-1): driftcore holds none of it.
TEST(TestSceneWords, DeclaresItsPerspectivesPanelsTabsAndCounts) {
  const drift::core::scene::SceneView view = SceneWords::view();
  const auto names = [](const auto& all) {
    std::vector<std::string> out;
    for (const auto& one : all) out.push_back(one.name);
    return out;
  };
  using Names = std::vector<std::string>;
  EXPECT_EQ(view.tool, "DriftSpec");
  EXPECT_EQ(names(view.perspectives), (Names{"structure", "behaviour", "logic"}));
  EXPECT_EQ(view.perspectives[1].opens, "tours");
  EXPECT_EQ(view.perspectives[2].opens, "req");
  EXPECT_EQ(names(view.panels), (Names{"uc", "req", "ver", "cst", "dia", "tours", "conv", "rules", "find", "cov"}));
  EXPECT_EQ(names(view.card), (Names{"ports", "contents", "relations", "reqs", "rules", "tours", "diagrams"}));
  EXPECT_EQ(names(view.counts), (Names{"static", "dynamic", "logic", "req", "ver", "uc", "rules"}));
  EXPECT_TRUE(view.links);
}

}  // namespace
