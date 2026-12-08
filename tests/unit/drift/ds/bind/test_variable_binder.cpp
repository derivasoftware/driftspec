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
#include "drift/ds/bind/MemberBinder.hpp"
#include "drift/ds/bind/MemberBodyBinder.hpp"
#include "drift/ds/bind/ModuleBinder.hpp"
#include "drift/ds/bind/PackageBinder.hpp"
#include "drift/ds/bind/SignatureBinder.hpp"
#include "drift/ds/bind/TypeBinder.hpp"
#include "drift/ds/bind/VariableBinder.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The parts every construct shares and a file read, for one binder's tests (DS-26).
class TestVariableBinder : public ::testing::Test {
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
  const drift::ds::bind::MemberBodyBinder bodies{fields, annotations};
  const drift::ds::bind::MemberBinder members{types, signatures, bodies};
  const drift::ds::bind::PackageBinder packages{fields, annotations};
  const drift::ds::bind::ModuleBinder modules{fields, annotations};
  const drift::ds::bind::ClassBinder classes{fields, annotations, extensions, members};
  const drift::ds::bind::VariableBinder variables{members};
  const drift::ds::bind::Dispatch dispatch{parser.language(), {&packages, &modules, &classes, &variables}};
  drift::core::parse::ParsedFile file;

  /// Binds `text` with the binders of the table, from its root.
  void bindText(const std::string& text) {
    file = parser.parseText("a.ds", text);
    ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    const drift::core::parse::TreeReader reader(file);
    const drift::ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "", ""};
    ctx.children(reader.root());
  }
  int attributes() const {
    int n = 0;
    for (const auto& [id, e] : model.entities()) n += e.kind == drift::ds::model::Kind::Attribute;
    return n;
  }
};

TEST_F(TestVariableBinder, ItBindsTheAttributeNode) { EXPECT_EQ(variables.kinds(), std::vector<std::string>{"attribute"}); }

TEST_F(TestVariableBinder, AModulesAttributeIsBoundInTheModule) {
  bindText("package p {\n  module m {\n    + RATE: float = 0.21\n  }\n}\n");
  const drift::ds::model::Entity* rate = model.find("p@m::RATE");
  ASSERT_NE(rate, nullptr);
  EXPECT_EQ(rate->kind, drift::ds::model::Kind::Attribute);
  EXPECT_EQ(rate->scope, "p@m");
  EXPECT_EQ(rate->field("type"), "float");
  EXPECT_EQ(rate->field("default"), "0.21");
}

TEST_F(TestVariableBinder, AClasssAttributeIsLeftToItsClass) {
  bindText("package p {\n  module m {\n    class Till {\n      - stock: int\n    }\n  }\n}\n");
  EXPECT_NE(model.find("p@m::Till::stock"), nullptr);
  EXPECT_EQ(attributes(), 1);  // bound once, by the class: not again as a variable of the module
}

}  // namespace
