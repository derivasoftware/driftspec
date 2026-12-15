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
#include "drift/ds/bind/SignatureBinder.hpp"
#include "drift/ds/bind/TypeBinder.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using drift::core::parse::TreeReader;
using drift::ds::parse::Field;

/// The parts every construct shares and a file read, for one binder's tests.
class TestTypeBinder : public ::testing::Test {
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

  const drift::ds::bind::Dispatch dispatch{parser.language(), {}};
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

TEST_F(TestTypeBinder, EveryNameOfATypeIsAReferenceAndAParameterIsNone) {
  file = parser.parseText("a.ds", "package p {\n  module m {\n    class Holder<T, U: Bound> {\n      - stock: Stock<T>\n    }\n  }\n}\n");
  const drift::core::parse::TreeReader reader(file);
  const drift::ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "p@m", "p@m"};
  const std::vector<std::string> params =
      drift::ds::bind::TypeBinder::params(reader, reader.child(find(reader.root(), "class"), Field::params));
  EXPECT_EQ(params, (std::vector<std::string>{"T", "U"}));
  const TSNode type = reader.child(find(reader.root(), "attribute"), Field::type);
  const std::string text = types.bind(type, ctx, "p@m", "p@m::Holder::stock", "owns", "", params, ctx.locationOf(type));
  EXPECT_EQ(text, "Stock<T>");
  ASSERT_EQ(notes.references.size(), 1U);  // T is the holder's parameter, never a class
  EXPECT_EQ(notes.references[0].relation, "owns");
  EXPECT_EQ(notes.references[0].multiplicity, "1");  // an ownership without one holds one
}

// the names a type writes, as the references read them, once each and in order, the holder's parameters left out (DS-1142)
TEST_F(TestTypeBinder, ATypesNamesAreEachNameItWritesOnceAndNoParameter) {
  std::vector<std::string> named;
  drift::ds::bind::TypeBinder::names("list[dict]", {}, named);
  drift::ds::bind::TypeBinder::names("dict[str, Link]", {}, named);
  drift::ds::bind::TypeBinder::names("Stock<T>", {"T"}, named);
  EXPECT_EQ(named, (std::vector<std::string>{"list", "dict", "str", "Link", "Stock"}));
}

}  // namespace
