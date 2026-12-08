#include <gtest/gtest.h>

#include <set>
#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/CallersProjector.hpp"

namespace {

/// A callers diagram's body (DS-677), projected straight from the calltree corpus.
class TestCallersProjector : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/calltree")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  drift::core::render::IrDocument project(const std::string& name) const {
    return drift::ds::render::CallersProjector(model, metamodel).project(*model.find("diagram:" + name));
  }
};

TEST_F(TestCallersProjector, ACallThatClosesACycleSaysSo) {
  bool cycle = false;
  for (const auto& e : project("CALLERS_load").edges)
    cycle = cycle || (e.from == "walk@tree::visit" && e.to == "walk@tree::visit" && e.label.rfind("↺", 0) == 0);
  EXPECT_TRUE(cycle);
}

TEST_F(TestCallersProjector, AnArrowClosesACycleExactlyWhenItsTwoEndsReachEachOther) {
  // a calls b, b calls c, c calls a: a cycle of three, no arrow of it to itself; d calls a from outside it, and the
  // cycle is told on the three arrows of the ring and on none other, read once for the drawing (DS-943)
  drift::ds::model::Model ring{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(ring, metamodel);
  binder.bind(parser.parseText("a.ds",
                               "package p {\n  module m {\n    function a(n: int) -> int\n    function b(n: int) -> int\n"
                               "    function c(n: int) -> int\n    function d(n: int) -> int\n"
                               "    sequence a {\n      -> b(n) -> x\n      return x\n    }\n"
                               "    sequence b {\n      -> c(n) -> x\n      return x\n    }\n"
                               "    sequence c {\n      -> a(n) -> x\n      return x\n    }\n"
                               "    sequence d {\n      -> a(n) -> x\n      return x\n    }\n  }\n}\n"
                               "diagram CALLERS_a {\n  kind: callers\n  include: p@m::a\n}\n"));
  drift::ds::check::CheckerFactory::make(ring, metamodel)->run(binder.notes());
  std::set<std::string> marked, plain;
  for (const auto& e : drift::ds::render::CallersProjector(ring, metamodel).project(*ring.find("diagram:CALLERS_a")).edges)
    (e.label.rfind("↺", 0) == 0 ? marked : plain).insert(e.from + ">" + e.to);
  EXPECT_EQ(marked, (std::set<std::string>{"p@m::a>p@m::b", "p@m::b>p@m::c", "p@m::c>p@m::a"}));
  EXPECT_EQ(plain, (std::set<std::string>{"p@m::d>p@m::a"}));
}

TEST_F(TestCallersProjector, AStackThatTurnsBackOnItselfIsHeadedSo) {
  bool back = false;
  for (const auto& n : project("STACKS_load").nodes) back = back || n.label.find("↺ back to visit") != std::string::npos;
  EXPECT_TRUE(back);
}

TEST_F(TestCallersProjector, EachFrameUnderTheFirstSaysWhereItsCallSits) {
  for (const auto& n : project("STACKS_load").nodes) {
    if (n.kind != "box" || n.label.rfind("#0", 0) == 0) continue;
    ASSERT_FALSE(n.sections.empty()) << n.id;
    EXPECT_EQ(n.sections[0][0].rfind("calls #", 0), 0u);
  }
}

}  // namespace
