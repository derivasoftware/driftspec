#include <gtest/gtest.h>

#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/StateProjector.hpp"

namespace {

/// A state diagram's body (DS-369): where the machine starts, its states and the jumps between them.
class TestStateProjector : public ::testing::Test {
 protected:
  /// The diagram `name` of tests/corpus/`corpus`, its model read and checked.
  const drift::ds::model::Entity& diagram(const std::string& corpus, const std::string& name) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/" + corpus)) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    return *model.find("diagram:" + name);
  }

  static const drift::core::render::IrNode* node(const drift::core::render::IrDocument& body, const std::string& id) {
    for (const auto& n : body.nodes) {
      if (n.id == id) return &n;
    }
    return nullptr;
  }

  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
};

TEST_F(TestStateProjector, TheMachineStartsAtADotAndItsStatesAreNodes) {
  const drift::core::render::IrDocument body = drift::ds::render::StateProjector(model, metamodel).project(diagram("states", "STM_Order"));
  ASSERT_NE(node(body, "shop@order::Order::state::initial"), nullptr);
  EXPECT_EQ(node(body, "shop@order::Order::state::initial")->kind, "initial");
  ASSERT_NE(node(body, "shop@order::Order::state::Paid"), nullptr);
  EXPECT_EQ(node(body, "shop@order::Order::state::Paid")->kind, "state");
  EXPECT_FALSE(body.edges.empty());
  EXPECT_TRUE(body.kind.empty());  // the head is IrExport's: a projector writes the body alone
  EXPECT_TRUE(body.title.empty());
}
}  // namespace
