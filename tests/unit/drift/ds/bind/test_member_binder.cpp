#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/core/parse/TreeReader.hpp"
#include "drift/ds/bind/AnnotationBinder.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/ClassBinder.hpp"
#include "drift/ds/bind/Dispatch.hpp"
#include "drift/ds/bind/ExtensionBinder.hpp"
#include "drift/ds/bind/FieldBinder.hpp"
#include "drift/ds/bind/FormulaBinder.hpp"
#include "drift/ds/bind/MemberBinder.hpp"
#include "drift/ds/bind/MemberBodyBinder.hpp"
#include "drift/ds/bind/ModuleBinder.hpp"
#include "drift/ds/bind/PackageBinder.hpp"
#include "drift/ds/bind/SignatureBinder.hpp"
#include "drift/ds/bind/TypeBinder.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using drift::core::parse::TreeReader;
using drift::ds::parse::Field;

/// The parts every construct shares and a file read, for one binder's tests.
class TestMemberBinder : public ::testing::Test {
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
  const drift::ds::bind::MemberBodyBinder bodies{fields, annotations};
  const drift::ds::bind::MemberBinder members{types, signatures, bodies};
  const drift::ds::bind::PackageBinder packages{fields, annotations};
  const drift::ds::bind::ModuleBinder modules{fields, annotations};
  const drift::ds::bind::ClassBinder classes{fields, annotations, extensions, members};
  const drift::ds::bind::Dispatch dispatch{parser.language(), {&packages, &modules, &classes}};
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

TEST_F(TestMemberBinder, AnAttributeOwnsItsTypeAndAMethodUsesItsSignature) {
  bindText("package p {\n  module m {\n    class Till {\n      - stock: Stock\n      + sell(item: Item) -> none\n    }\n  }\n}\n");
  const drift::ds::model::Entity* stock = model.find("p@m::Till::stock");
  ASSERT_NE(stock, nullptr);
  EXPECT_EQ(stock->kind, drift::ds::model::Kind::Attribute);
  EXPECT_TRUE(refers("p@m::Till::stock", "Stock", "owns"));
  const drift::ds::model::Entity* sell = model.find("p@m::Till::sell");
  ASSERT_NE(sell, nullptr);
  EXPECT_EQ(sell->kind, drift::ds::model::Kind::Method);
  EXPECT_TRUE(refers("p@m::Till::sell", "Item", "uses"));
}

TEST_F(TestMemberBinder, AMemberOfAClassBindsAlone) {
  file = parser.parseText("a.ds", "package p {\n  module m {\n    class Till {\n      + sell() -> none\n    }\n  }\n}\n");
  const drift::core::parse::TreeReader reader(file);
  const drift::ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "p@m", "p@m"};
  drift::ds::model::Entity till;
  till.kind = drift::ds::model::Kind::Class;
  till.id = "p@m::Till";
  till.name = "Till";
  till.scope = "p@m";
  const TSNode method = find(reader.root(), "method");
  members.bind(method, ctx, till, {}, {}, drift::ds::bind::Overloads(reader, ts_node_parent(method)));
  ASSERT_NE(model.find("p@m::Till::sell"), nullptr);
  EXPECT_TRUE(related("contains", "p@m::Till", "p@m::Till::sell"));
}

}  // namespace
