#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/core/parse/TreeReader.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/Dispatch.hpp"
#include "drift/ds/bind/StyleBinder.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// A style block bound alone (DS-1336): kept whole with its place, each rule driftcore leaves out a finding.
class TestStyleBinder : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::ds::bind::Notes notes;
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const drift::ds::bind::StyleBinder styles{};
  const drift::ds::bind::Dispatch dispatch{parser.language(), {&styles}};
  drift::core::parse::ParsedFile file;

  void bindText(const std::string& text) {
    file = parser.parseText("s.ds", text);
    const drift::core::parse::TreeReader reader(file);
    const drift::ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "", ""};
    ctx.children(reader.root());
  }
};

TEST_F(TestStyleBinder, ItTakesStyleBlocks) { EXPECT_EQ(styles.kinds(), std::vector<std::string>{"style"}); }

/// A block is kept from just after its opening brace to just before its closing one, at the place of its brace.
TEST_F(TestStyleBinder, ABlockIsKeptWholeWhereItsBraceIs) {
  bindText("\nstyle   {  in p: dim\n  id p::A: bold\n}\nstyle {}\n");
  ASSERT_EQ(model.styles().size(), 2u);
  EXPECT_EQ(model.styles()[0].text, "  in p: dim\n  id p::A: bold\n");
  EXPECT_EQ(model.styles()[0].location.file, "s.ds");
  EXPECT_EQ(model.styles()[0].location.line, 2);
  EXPECT_EQ(model.styles()[0].location.column, 9);
  EXPECT_EQ(model.styles()[1].text, "");
  EXPECT_TRUE(model.findings().empty());
}

/// Each rule driftcore's reader leaves out is an E-STYLE-RULE error at its own line, with the reader's words.
TEST_F(TestStyleBinder, EachRuleTheCoreLeavesOutIsAnErrorAtItsLine) {
  bindText("style {\n  in p: dim\n  colour p: dim\n  id p: glow yes\n}\n");
  ASSERT_EQ(model.findings().size(), 2u);
  EXPECT_EQ(model.findings()[0].code, "E-STYLE-RULE");
  EXPECT_EQ(model.findings()[0].location.line, 3);
  EXPECT_EQ(model.findings()[1].location.line, 4);
  EXPECT_NE(model.findings()[1].message.find("glow"), std::string::npos);
  EXPECT_EQ(model.styles().size(), 1u);  // the block is kept whole: driftcore leaves the rules out again
}

}  // namespace
