#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using drift::ds::parse::DriftSpecLanguage;
using drift::ds::parse::Field;

/// DriftSpec as driftcore reads it (DS-649): its grammar, ".ds", and every field of the grammar by its name, at the
/// place of each value of Field, none more.
TEST(TestDriftSpecLanguage, EveryFieldIsAFieldOfTheGrammarByItsName) {
  const auto& language = *DriftSpecLanguage::language();
  ASSERT_NE(language.grammar, nullptr);
  EXPECT_EQ(language.extension, ".ds");
  const uint32_t count = ts_language_field_count(language.grammar);
  EXPECT_EQ(static_cast<uint32_t>(Field::visibility) + 1, count);
  ASSERT_EQ(language.fields.size(), count);
  for (uint32_t i = 0; i < count; ++i) {
    const char* name = DriftSpecLanguage::nameOf(static_cast<Field>(i));
    EXPECT_EQ(language.fields[i], name);
    EXPECT_NE(ts_language_field_id_for_name(language.grammar, name, static_cast<uint32_t>(std::strlen(name))), 0) << name;
  }
  EXPECT_STREQ(DriftSpecLanguage::nameOf(Field::operator_), "operator");
  EXPECT_STREQ(DriftSpecLanguage::nameOf(Field::else_scenario), "else_scenario");
}

/// Where a syntax error sits is said in DriftSpec's words (DS-523): the nearest declaration of its table, and the top
/// of the file elsewhere. The language is made once and shared.
TEST(TestDriftSpecLanguage, ItSaysWhereAnErrorSitsInDriftSpecsWords) {
  const auto language = DriftSpecLanguage::language();
  EXPECT_EQ(language, DriftSpecLanguage::language());
  EXPECT_EQ(language->places.size(), 16u);
  const auto said = [&language](const std::string& node) {
    for (const auto& p : language->places)
      if (p.first == node) return p.second;
    return std::string();
  };
  EXPECT_EQ(said("rule"), "in a rule");  // not the module around it (DS-853, LANG-04)
  EXPECT_EQ(said("definition"), "in a definition");
  EXPECT_EQ(language->places.front(), std::make_pair(std::string("class_body"), std::string("in a class")));
  EXPECT_EQ(language->elsewhere, "at the top of the file");
}

/// What a place that takes an annotation or a field is completed with is said in DriftSpec's words (DS-652), after the
/// keywords: a member's visibility marks (DS-614, audit SIN-08: a member written with none was never told them), then
/// "@annotation", then "key: value".
TEST(TestDriftSpecLanguage, ItSaysWhatAnAnnotationAndAFieldAreCompletedWith) {
  const auto language = DriftSpecLanguage::language();
  ASSERT_TRUE(language->symbolWords.has_value());
  EXPECT_EQ(*language->symbolWords, (std::vector<std::pair<std::string, std::string>>{
                                        {"+", "+"}, {"-", "-"}, {"#", "#"}, {"@", "@annotation"}, {"name", "key: value"}}));
}

}  // namespace
