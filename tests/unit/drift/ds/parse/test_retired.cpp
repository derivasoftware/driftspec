#include <gtest/gtest.h>

#include <string>

#include "drift/ds/parse/Retired.hpp"

namespace {

using drift::ds::parse::Retired;

/// The constructs the grammar has retired, kept next to it (DS-1154, REQ-01696-1): today one, extern, which DS-18
/// retired when a name nobody designs became text.
TEST(TestRetired, TheListNamesExternRetiredByDS18) {
  ASSERT_EQ(Retired::all().size(), 1u);
  const Retired& retired = Retired::all().front();
  EXPECT_EQ(retired.name(), "extern");
  EXPECT_EQ(retired.card(), "DS-18");
  EXPECT_EQ(retired.mark(), "without extern (DS-18)");
}

/// An extern module is taken out whole, nested braces, a brace in a comment and in a string counted right, and its
/// lines left empty, so what follows stays on its line.
TEST(TestRetired, AnExternModuleIsTakenOutAndTheLinesStay) {
  const Retired& retired = Retired::all().front();
  const std::string text =
      "package shop {\n"
      "  extern module std {        // names only {\n"
      "    class string\n"
      "    class map<K, V> {\n"
      "      + at(k: K) -> V   // \"}\"\n"
      "    }\n"
      "  }\n"
      "  extern module tree_sitter { class TSNode }\n"
      "  module store {\n"
      "  }\n"
      "}\n";
  EXPECT_EQ(retired.takeOut(text),
            "package shop {\n"
            "\n\n\n\n\n\n"  // the six lines of std
            "\n"            // tree_sitter's one
            "  module store {\n"
            "  }\n"
            "}\n");
}

/// A text with no extern module is itself, and so is one whose extern module is not closed: that is not this
/// construct, and the version stays as it was written.
TEST(TestRetired, ATextWithoutItOrWithItOpenIsItself) {
  const Retired& retired = Retired::all().front();
  const std::string none = "package shop {\n  module external {\n  }\n}\n";
  EXPECT_EQ(retired.takeOut(none), none);
  const std::string open = "package shop {\n  extern module std {\n    class string\n";
  EXPECT_EQ(retired.takeOut(open), open);
}

}  // namespace
