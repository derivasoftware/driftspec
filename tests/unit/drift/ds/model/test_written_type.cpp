#include <gtest/gtest.h>

#include <string>

#include "drift/ds/model/WrittenType.hpp"

namespace {

std::string unqualified(const std::string& text) { return drift::ds::model::WrittenType(text).unqualified(); }

/// A type as the design writes it (DS-390): read without the names that qualify it.
TEST(TestWrittenType, ATypeReadsWithoutTheNamesThatQualifyIt) {
  EXPECT_EQ(unqualified("std::vector<model::Entity>"), "vector<Entity>");
  EXPECT_EQ(unqualified("std::map<std::string, ds::model::Entity*>"), "map<string, Entity*>");
  EXPECT_EQ(unqualified("int"), "int");
  EXPECT_EQ(unqualified(""), "");
}

TEST(TestWrittenType, OnlyAWholeNameQualifiesNeverAPartOfALongerWord) {
  EXPECT_EQ(unqualified("9a::b"), "9a::b");                              // a word that starts with a digit is no name
  EXPECT_EQ(unqualified("a::::b"), "::b");                               // a name and its ::, then what is left as written
  EXPECT_EQ(unqualified("::x"), "::x");                                  // no name before the ::
  EXPECT_EQ(unqualified("a :: b"), "a :: b");                            // the :: must follow the name
  EXPECT_EQ(unqualified("Map<K, V>::iterator"), "Map<K, V>::iterator");  // > is no name
}

/// The idea a contract compares (DS-1105): the type unqualified and with no space, one function both checks call.
TEST(TestWrittenType, TheIdeaOfATypeIsItUnqualifiedWithNoSpace) {
  const auto idea = [](const std::string& text) { return drift::ds::model::WrittenType(text).idea(); };
  EXPECT_EQ(idea("std::map<std::string, ds::model::Entity*>"), "map<string,Entity*>");
  EXPECT_EQ(idea("map<string,Entity*>"), "map<string,Entity*>");
  EXPECT_EQ(idea("std::vector<std::string>"), "vector<string>");
  EXPECT_NE(idea("std::vector<std::string>"), idea("std::set<std::string>"));
  EXPECT_EQ(idea("long long"), "longlong");
  EXPECT_EQ(idea(""), "");
}

}  // namespace
