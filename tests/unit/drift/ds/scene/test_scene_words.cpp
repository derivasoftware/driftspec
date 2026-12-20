#include <gtest/gtest.h>

#include <map>
#include <string>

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

}  // namespace
