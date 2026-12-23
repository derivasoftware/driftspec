#include <gtest/gtest.h>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

class TestBinder : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};

  void bindText(const std::string& text) {
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("t.ds", text));
  }
};

// @verifies VER-00044-2
TEST_F(TestBinder, PackagesQualifyWithAtAndModulesWithColons) {
  bindText("package ds { module lsp { class LspClient { + send(msg: int) -> bool } } }");
  EXPECT_NE(model.find("ds@lsp::LspClient"), nullptr);
  EXPECT_NE(model.find("ds@lsp::LspClient::send"), nullptr);
  EXPECT_EQ(model.find("ds@ds::lsp::LspClient"), nullptr);
}

// @verifies VER-00017-2
// @verifies VER-00042-2
// @verifies VER-00052-1
TEST_F(TestBinder, ModulesCanBeReopenedAcrossFilesButClassesCannot) {
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds", "package ds { module m { class A { } } }"));
  binder.bind(parser.parseText("b.ds", "package ds { module m { class B { } } }"));
  binder.bind(parser.parseText("c.ds", "package ds { module m { class A { } } }"));
  binder.bind(parser.parseText("d.ds", "package ds { package inner { module n { class C { } } } }"));
  binder.bind(parser.parseText("e.ds", "package ds { package inner { module n { class D { } } } }"));
  EXPECT_NE(model.find("ds@m::A"), nullptr);
  EXPECT_NE(model.find("ds@m::B"), nullptr);
  ASSERT_EQ(model.findings().size(), 1u);
  EXPECT_EQ(model.findings()[0].code, "E-DUPLICATE-IDENTITY");
  // a box reopened adds no relation: one contains from its owner, however many files (DS-48)
  auto contains = [this](const std::string& from, const std::string& to) {
    int n = 0;
    for (const auto& r : model.index().all()) n += r.kind == "contains" && r.from == from && r.to == to;
    return n;
  };
  EXPECT_EQ(contains("ds", "ds@m"), 1);
  EXPECT_EQ(contains("ds", "ds@inner"), 1);
  EXPECT_EQ(contains("ds@inner", "ds@inner@n"), 1);
}

// @verifies VER-00033-1
TEST_F(TestBinder, NestingGivesTheRelation) {
  // a field value runs to the end of its line, so closing braces take their own line
  bindText("package ds {\n requirement R-1 {\n title: t\n verification V-1 {\n test: x\n }\n }\n}\n");
  bool verifies = false;
  for (const auto& r : model.index().all()) verifies |= (r.kind == "verifies" && r.from == "V-1" && r.to == "R-1");
  EXPECT_TRUE(verifies);
  ASSERT_NE(model.find("R-1"), nullptr);
  EXPECT_EQ(model.find("R-1")->fields.at("title"), "t");
}

// @verifies VER-00130-1
TEST_F(TestBinder, AnAnnotationWordTheLanguageDoesNotKnowIsReportedAndKept) {
  bindText("package ds {\n  module m {\n    class C {\n      @requirment R-1\n      @requirement R-1\n    }\n  }\n}\n");
  ASSERT_EQ(model.findings().size(), 1u);
  EXPECT_EQ(model.findings()[0].code, "W-ANNOTATION-UNKNOWN");
  EXPECT_NE(model.findings()[0].message.find("@requirment"), std::string::npos);
  EXPECT_EQ(model.findings()[0].location.line, 4);
}

}  // namespace
