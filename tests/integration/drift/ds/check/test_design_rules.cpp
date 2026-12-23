// @verifies VER-00094-4
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "DesignRules.hpp"
#include "drift/ds/check/Selection.hpp"

namespace {

using drift::ds::test::DesignRules;

/// The shortcut the Principles tests take (DS-872): they run the rule check and the steps it needs, not every step. It
/// holds only if both find the same broken rules, on ds's design as it is and with violations of different kinds
/// written into it (a class, a sequence, a door, an emitter).
class TestDesignRules : public ::testing::Test {
 protected:
  static std::vector<std::string> sorted(std::vector<std::string> rules) {
    std::sort(rules.begin(), rules.end());
    return rules;
  }
  static void same(const std::vector<DesignRules::Edit>& edits) {
    const auto every = sorted(DesignRules::broken(edits, drift::ds::check::Selection::every()));
    EXPECT_EQ(sorted(DesignRules::broken(edits)), every);
    if (!edits.empty()) EXPECT_FALSE(every.empty()) << "the edit breaks no rule, so it shows nothing";
  }
};

TEST_F(TestDesignRules, TheRuleCheckAloneFindsWhatEveryStepFindsInTheDesignAsItIs) { same({}); }

TEST_F(TestDesignRules, TheRuleCheckAloneFindsWhatEveryStepFindsInABrokenClass) {
  same({{"ds/bind.ds", "    class PackageBinder : INodeBinder {", "      - refs model_: model::Model\n"}});
}

TEST_F(TestDesignRules, TheRuleCheckAloneFindsWhatEveryStepFindsInABrokenSequence) {
  same({{"ds/bind.ds", "      local metamodel: model::Metamodel        // the context's",
         "      self -> metamodel.buildCodes() -> codes\n"}});
}

TEST_F(TestDesignRules, TheRuleCheckAloneFindsWhatEveryStepFindsInABrokenDoor) {
  same({{"ds/app.ds", "    class CommandLine {", "      - owns model_: model::Model\n"}});
}

TEST_F(TestDesignRules, TheRuleCheckAloneFindsWhatEveryStepFindsInABrokenEmitter) {
  same({{"ds/render.ds", "    sequence IrExport::document {", "      local sink: driftcore@drift@core::emit::JsonSink\n"}});
}

/// driftspec's design is read with driftcore's beside it (DS-975): a rule ds's design writes about driftcore is decided
/// by what driftcore's own design states. driftcore declares its memory's Arena, Region and Block, which depend on each
/// other; driftspec's design declares nothing of driftcore's memory since its copy went (DS-949), so with driftcore
/// not read the rule would find nothing.
// @verifies VER-00906-1
TEST_F(TestDesignRules, ARuleAboutDriftcoreIsDecidedByWhatDriftcoresOwnDesignStates) {
  const auto broken = DesignRules::broken({{"ds/emit.ds", "module ds {",
                                            "  rule test-memory-keeps-to-itself {\n"
                                            "    title: no class of driftcore's memory depends on another of it\n"
                                            "    for class c in driftcore@drift@core::memory\n"
                                            "    never depends(c, x), x in driftcore@drift@core::memory\n"
                                            "  }\n"}});
  EXPECT_TRUE(DesignRules::has(broken, "driftspec@drift@ds::test-memory-keeps-to-itself"));
}

}  // namespace
