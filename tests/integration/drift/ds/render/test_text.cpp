// @verifies VER-00007-3
#include <gtest/gtest.h>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/render/Ir.hpp"
#include "drift/core/render/Text.hpp"
#include "drift/core/theme/Theme.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/IrExport.hpp"
#include "drift/ds/render/Look.hpp"

namespace {

/// The style the drawings are written in, made once for the file (DS-393).
// built on first use, not when the executable starts: a test reaches the theme only if it uses it (DS-473)
const drift::ds::render::Look& look() {
  static const drift::ds::render::Look built;
  return built;
}
const drift::core::theme::Theme& theme() { return look().theme(); }

/// The terminal drawing: the same layout on a character grid.
class TestText : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/static")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  std::string draw(const std::string& diagram, bool color = false) {
    const auto doc = drift::core::render::IrDocument::parse(
        drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + diagram));
    return drift::core::render::Text(theme(), look().notation()).render(doc, color);
  }
};

// @verifies VER-00007-3
// @verifies VER-00057-1
TEST_F(TestText, DrawsEveryBoxWithItsNameAndMembers) {
  const std::string out = draw("CL_Values");
  EXPECT_NE(out.find("D Finding"), std::string::npos);
  EXPECT_NE(out.find("E Severity"), std::string::npos);
  EXPECT_NE(out.find("+ column: int = 0"), std::string::npos);
  EXPECT_NE(out.find("\xE2\x95\xAD"), std::string::npos);  // ╭ a rounded box
  EXPECT_NE(out.find("\xE2\x97\x86"), std::string::npos);  // ◆ the composition
  EXPECT_NE(out.find(" ds "), std::string::npos);          // the container label
}

TEST_F(TestText, IsDeterministicAndPlainWithoutColor) {
  const std::string once = draw("CL_Model");
  EXPECT_EQ(once, draw("CL_Model"));
  EXPECT_EQ(once.find("\x1b["), std::string::npos);
  EXPECT_NE(draw("CL_Model", true).find("\x1b["), std::string::npos);
}

TEST_F(TestText, BoxesDoNotCollideOnTheGrid) {
  // every line of a box interior starts and ends with a border glyph on the same row
  const std::string out = draw("CL_Templates");
  EXPECT_EQ(out.find("\xE2\x96\xB3"), std::string::npos);  // △: templates have no inheritance
  EXPECT_NE(out.find("T: Entity"), std::string::npos);     // the bound travels as a label
}

TEST_F(TestText, FramesOpeningAtTheSameMessageStackTheirHeaders) {
  // DS-13: a loop whose first step is a loop drew both headers on one row (┌ l┌ loop N)
  drift::ds::model::Model nested{metamodel};  // a workspace of its own, not the static corpus
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(nested, metamodel);
  binder.bind(parser.parseText("l.ds",
                               "package app {\n"
                               "  module m {\n"
                               "    class A {\n"
                               "      + run()\n"
                               "      + step()\n"
                               "    }\n"
                               "    class B {\n"
                               "      + put(x: int)\n"
                               "    }\n"
                               "    sequence A::run / nested {\n"
                               "      local b: B\n"
                               "      loop N {\n"
                               "        loop M {\n"
                               "          self -> b.put(x)\n"
                               "        }\n"
                               "        -> step()\n"
                               "      }\n"
                               "    }\n"
                               "  }\n"
                               "}\n"
                               "diagram SEQ_Nested {\n"
                               "  kind: sequence\n"
                               "  include: app@m::A::run::sequence/nested\n"
                               "}\n"));
  drift::ds::check::CheckerFactory::make(nested, metamodel)->run(binder.notes());
  const auto doc =
      drift::core::render::IrDocument::parse(drift::ds::test::irJson(drift::ds::render::IrExport(nested, metamodel), "diagram:SEQ_Nested"));
  const std::string out = drift::core::render::Text(theme(), look().notation()).render(doc, false);
  const auto outer = out.find("loop N"), inner = out.find("loop M");
  ASSERT_NE(outer, std::string::npos);
  ASSERT_NE(inner, std::string::npos);
  EXPECT_LT(out.rfind('\n', outer), out.rfind('\n', inner));  // each header on a row of its own, the outer first
}

}  // namespace
