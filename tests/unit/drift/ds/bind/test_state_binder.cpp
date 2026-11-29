#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/core/parse/TreeReader.hpp"
#include "drift/ds/bind/AnnotationBinder.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/Dispatch.hpp"
#include "drift/ds/bind/ExtensionBinder.hpp"
#include "drift/ds/bind/FieldBinder.hpp"
#include "drift/ds/bind/FormulaBinder.hpp"
#include "drift/ds/bind/ModuleBinder.hpp"
#include "drift/ds/bind/PackageBinder.hpp"
#include "drift/ds/bind/SignatureBinder.hpp"
#include "drift/ds/bind/StateBinder.hpp"
#include "drift/ds/bind/TypeBinder.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using drift::core::parse::TreeReader;
using drift::ds::parse::Field;

/// The parts every construct shares and a file read, for one binder's tests.
class TestStateBinder : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::ds::bind::Notes notes;
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const drift::ds::bind::FieldBinder fields{};
  const drift::ds::bind::AnnotationBinder annotations{};
  const drift::ds::bind::ExtensionBinder extensions{annotations};
  const drift::ds::bind::TypeBinder types{};
  const drift::ds::bind::SignatureBinder signatures{types};
  const drift::ds::bind::FormulaBinder formulas{};
  const drift::ds::bind::PackageBinder packages{fields, annotations};
  const drift::ds::bind::ModuleBinder modules{fields, annotations};
  const drift::ds::bind::StateBinder states{fields, annotations};
  const drift::ds::bind::Dispatch dispatch{parser.language(), {&packages, &modules, &states}};
  drift::core::parse::ParsedFile file;

  /// The first node of `type` under `node`, depth first.
  static TSNode find(TSNode node, const char* type) {
    if (TreeReader::is(node, type)) return node;
    for (uint32_t i = 0; i < ts_node_named_child_count(node); ++i) {
      const TSNode found = find(ts_node_named_child(node, i), type);
      if (!ts_node_is_null(found)) return found;
    }
    return TSNode{};
  }
  /// Binds `text` with the binders of the table, from its root.
  void bindText(const std::string& text) {
    file = parser.parseText("a.ds", text);
    const drift::core::parse::TreeReader reader(file);
    const drift::ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "", ""};
    ctx.children(reader.root());
  }
  bool related(const std::string& kind, const std::string& from, const std::string& to) const {
    for (const auto& r : model.index().fromOfKind(from, kind))
      if (r.to == to) return true;
    return false;
  }
  bool refers(const std::string& from, const std::string& target, const std::string& relation) const {
    for (const auto& r : notes.references)
      if (r.from == from && r.target == target && r.relation == relation) return true;
    return false;
  }
};

TEST_F(TestStateBinder, ItTakesStateMachines) { EXPECT_EQ(states.kinds(), std::vector<std::string>{"state"}); }

TEST_F(TestStateBinder, AStateMachineIsTheBehaviourOfItsClassWithItsTransitionsAndEvents) {
  bindText("package p {\n  module m {\n    state Stock {\n      initial Full\n      Full -> Empty on take\n    }\n  }\n}\n");
  const drift::ds::model::Entity* state = model.find("p@m::Stock::state");
  ASSERT_NE(state, nullptr);
  EXPECT_EQ(state->kind, drift::ds::model::Kind::State);
  EXPECT_EQ(state->field("initial"), "Full");
  ASSERT_EQ(state->transitions.size(), 1u);  // a record, not joined text (DS-384)
  EXPECT_EQ(state->transitions[0].from, "Full");
  EXPECT_EQ(state->transitions[0].to, "Empty");
  EXPECT_EQ(state->transitions[0].event, "take");
  EXPECT_TRUE(state->field("transitions").empty());
  EXPECT_TRUE(refers("p@m::Stock::state", "Stock", "behaviour-of"));
  ASSERT_EQ(notes.events.size(), 1U);  // the event, for the checker to find on Stock
  EXPECT_EQ(notes.events[0].event, "take");
}

/// The states a machine ends in, as every `final` line names them, in order (DS-442).
TEST_F(TestStateBinder, TheFinalStatesAreThoseEveryFinalLineNames) {
  bindText(
      "package p {\n  module m {\n    state Stock {\n      initial Full\n      final Empty, Gone\n      final Sold\n"
      "      Full -> Empty on take\n    }\n  }\n}\n");
  const drift::ds::model::Entity* state = model.find("p@m::Stock::state");
  ASSERT_NE(state, nullptr);
  EXPECT_EQ(state->field("final"), "Empty, Gone, Sold");
}

}  // namespace
