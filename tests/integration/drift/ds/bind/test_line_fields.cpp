// @verifies VER-00781-1
#include <gtest/gtest.h>

#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// A field written on one line: where its text ends (REQ-00781-1).
class TestLineFields : public ::testing::Test {
 protected:
  /// The title of a requirement whose line is `title: <written>`.
  std::string titleOf(const std::string& written) const {
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("a.ds", "package p {\n  requirement REQ-00001-1 {\n    title: " + written + "\n  }\n}\n");
    EXPECT_FALSE(file.hasSyntaxErrors) << written;
    binder.bind(file);
    const auto* e = model.find("REQ-00001-1");
    return e ? e->field("title") : "no requirement";
  }
  const drift::ds::model::Metamodel metamodel;
};

TEST_F(TestLineFields, AnAddressIsKeptWhole) {
  for (const char* written :
       {"see https://example.com/spec for it", "http://a.b/c//d twice", "file:///etc/x", "/usr//lib", "a/b and 1 / 2", "a\fb\vc\u00a0d"})
    EXPECT_EQ(titleOf(written), written);
}

TEST_F(TestLineFields, ACommentEndsTheField) {
  EXPECT_EQ(titleOf("First // a comment"), "First");
  EXPECT_EQ(titleOf("see https://a.b // gone // too"), "see https://a.b");
  EXPECT_EQ(titleOf("First //glued to its word"), "First");
}

}  // namespace
