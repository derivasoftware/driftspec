#include <gtest/gtest.h>

#include <memory>
#include <utility>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Fragments.hpp"
#include "drift/ds/model/Specs.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using Tops = std::map<std::string, std::vector<std::string>>;

/// A fragment of a file, empty: what the cache hands on is whatever it is given.
drift::ds::bind::Fragment fragmentOf(const std::string& path) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  return drift::ds::bind::Fragment(parser.parseText(path, "package p {\n}\n"), std::make_shared<drift::ds::model::Names>());
}

/// What a bind leaves is what the next takes (DS-1255); a file no longer read leaves none; the counts are the last
/// bind's.
TEST(TestFragments, WhatOneBindLeavesTheNextTakes) {
  drift::ds::bind::Fragments fragments;
  const auto two = drift::ds::model::Specs::of({}, Tops{{"a.ds", {"shop"}}, {"b.ds", {"shop"}}});
  fragments.begin(two);
  EXPECT_FALSE(fragments.take("a.ds", ""));
  fragments.keep("a.ds", "", fragmentOf("a.ds"), false);
  fragments.keep("b.ds", "", fragmentOf("b.ds"), false);
  fragments.end();
  EXPECT_EQ(fragments.bound(), 2u);
  EXPECT_EQ(fragments.replayed(), 0u);
  const auto one = drift::ds::model::Specs::of({}, Tops{{"a.ds", {"shop"}}});
  fragments.begin(one);
  auto a = fragments.take("a.ds", "");
  ASSERT_TRUE(a);
  EXPECT_FALSE(fragments.take("a.ds", "")) << "handed over once";
  fragments.keep("a.ds", "", std::move(*a), true);
  fragments.end();
  EXPECT_EQ(fragments.replayed(), 1u);
  EXPECT_EQ(fragments.bound(), 0u);
  fragments.begin(two);
  EXPECT_FALSE(fragments.take("b.ds", "")) << "b.ds was not read by the bind before";
  EXPECT_TRUE(fragments.take("a.ds", ""));
}

/// Another top package written, or other specs, name artefacts otherwise: every fragment goes (REQ-00906-1).
TEST(TestFragments, AnotherSpecOrTopPackageLetsEveryFragmentGo) {
  drift::ds::bind::Fragments fragments;
  fragments.begin(drift::ds::model::Specs::of({}, Tops{{"a.ds", {"shop"}}}));
  fragments.keep("a.ds", "", fragmentOf("a.ds"), false);
  fragments.end();
  fragments.begin(drift::ds::model::Specs::of({}, Tops{{"a.ds", {"shop", "home"}}}));
  EXPECT_FALSE(fragments.take("a.ds", ""));
  fragments.keep("a.ds", "", fragmentOf("a.ds"), false);
  fragments.end();
  fragments.begin(drift::ds::model::Specs::of({"design", "other"}, Tops{{"a.ds", {"shop", "home"}}}));
  EXPECT_FALSE(fragments.take("a.ds", ""));
}

/// A file read in another spec names its artefacts otherwise (REQ-00907-1): its fragment goes, the others stay.
TEST(TestFragments, AFileReadInAnotherSpecLetsItsFragmentGo) {
  drift::ds::bind::Fragments fragments;
  const auto specs = drift::ds::model::Specs::of({}, Tops{{"a.ds", {"shop"}}, {"b.ds", {"shop"}}});
  fragments.begin(specs);
  fragments.keep("a.ds", "one", fragmentOf("a.ds"), false);
  fragments.keep("b.ds", "one", fragmentOf("b.ds"), false);
  fragments.end();
  fragments.begin(specs);
  EXPECT_FALSE(fragments.take("a.ds", "two"));
  EXPECT_TRUE(fragments.take("b.ds", "one"));
}

}  // namespace
