#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/core/parse/TreeReader.hpp"
#include "ds/bind/AnnotationBinder.hpp"
#include "ds/bind/BindContext.hpp"
#include "ds/bind/Dispatch.hpp"
#include "ds/bind/ExtensionBinder.hpp"
#include "ds/bind/FieldBinder.hpp"
#include "ds/bind/FormulaBinder.hpp"
#include "ds/bind/SignatureBinder.hpp"
#include "ds/bind/TypeBinder.hpp"
#include "ds/model/Metamodel.hpp"
#include "ds/model/Model.hpp"
#include "ds/parse/DriftSpecLanguage.hpp"

namespace {

using drift::core::parse::TreeReader;
using ds::parse::Field;

/// The parts every construct shares and a file read, for one binder's tests.
class TestExtensionBinder : public ::testing::Test {
 protected:
  const ds::model::Metamodel metamodel;
  ds::model::Model model{metamodel};
  ds::bind::Notes notes;
  drift::core::parse::Parser parser{ds::parse::DriftSpecLanguage::language()};
  const ds::bind::FieldBinder fields{};
  const ds::bind::AnnotationBinder annotations{};
  const ds::bind::ExtensionBinder extensions{annotations};
  const ds::bind::TypeBinder types{};
  const ds::bind::SignatureBinder signatures{types};
  const ds::bind::FormulaBinder formulas{};

  const ds::bind::Dispatch dispatch{parser.language(), {}};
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
    const ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "", ""};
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

TEST_F(TestExtensionBinder, ABlockOfAnnotationsOnlyExtendsAndExpectsWhatNothingDefinedYet) {
  file = parser.parseText("a.ds", "package p {\n  module m {\n    class A {\n      @requirement REQ-00001-1\n    }\n  }\n}\n");
  const drift::core::parse::TreeReader reader(file);
  const ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "p@m", "p@m"};
  const TSNode cls = find(reader.root(), "class");
  const TSNode body = reader.child(cls, Field::body);
  EXPECT_TRUE(ds::bind::ExtensionBinder::extends(body));
  EXPECT_FALSE(ds::bind::ExtensionBinder::extends(find(reader.root(), "module")));  // a module holds a class: a definition
  extensions.bind(body, ctx, "p@m::A", ds::model::Kind::Class, "A", "p@m", ctx.locationOf(cls));
  const ds::model::Entity* expected = model.find("p@m::A");
  ASSERT_NE(expected, nullptr);
  EXPECT_TRUE(expected->expected);
  ASSERT_EQ(notes.references.size(), 1U);
  EXPECT_EQ(notes.references[0].from, "p@m::A");
}

}  // namespace
