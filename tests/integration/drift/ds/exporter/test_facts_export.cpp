// @verifies VER-01307-1
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "drift/core/facts/FactBase.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/export/FactsExport.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using drift::core::facts::Containment;
using drift::core::facts::FactBase;
using drift::core::facts::FieldClass;
using drift::core::facts::Perspective;

/// A checked design written into a fact base (REQ-01307-1): a class with members and a requirement it satisfies, an
/// approved requirement nothing realises, an annotation the language does not know, and a sequence of twelve messages,
/// whose ids m0 to m11 do not sort as written.
class TestFactsExport : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  FactBase facts;

  void SetUp() override {
    std::string calls;
    for (int i = 0; i < 12; ++i) calls += "        -> add(" + std::to_string(i) + ")\n";
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("shop.ds",
                                       "package shop {\n  module store {\n"
                                       "    requirement REQ-00001-1 {\n      title: The cart shall total its lines\n    }\n"
                                       "    requirement REQ-00002-1 {\n      status: approved\n"
                                       "      title: The cart shall keep its owner\n    }\n"
                                       "    class Cart {\n      @requirement REQ-00001-1\n"
                                       "      - lines: Line\n      - owner: Customer\n"
                                       "      + total() -> int\n      + add(x: int) -> int\n    }\n"
                                       "    class Line {\n      @bogus Cart\n    }\n"
                                       "    sequence Cart::total {\n" +
                                           calls + "    }\n  }\n}\n");
    ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    drift::ds::exporter::FactsExport(metamodel).fill(model, {"design"}, facts);
  }
};

/// Every entity of the model is a fact by its id, of its kind, inside its scope, with its name and every field it
/// carries; every relation the index holds is one; so is every finding and every open item of coverage, binding its
/// subject; the frame names ds and its version (REQ-01307-1).
TEST_F(TestFactsExport, EveryEntityRelationAndFindingOfTheModelIsAFact) {
  ASSERT_TRUE(facts.sealed());
  EXPECT_EQ(facts.entities(), model.entities().size());
  for (const auto& [id, e] : model.entities()) {
    const std::uint32_t at = facts.entityOf(id);
    ASSERT_NE(at, FactBase::none()) << id;
    EXPECT_EQ(facts.kindName(facts.kindOf(at)), metamodel.nameOf(e.kind)) << id;
    EXPECT_EQ(facts.parentKey(at), e.scope) << id;
    EXPECT_EQ(facts.valueOf(at, "@name"), std::string_view(e.name)) << id;
    for (const auto& [key, value] : e.fields) EXPECT_EQ(facts.valueOf(at, key), std::string_view(value)) << id << " " << key;
  }
  EXPECT_EQ(facts.relations(), model.index().all().size());
  const std::uint32_t satisfies = facts.relationKindNamed("satisfies");
  ASSERT_EQ(facts.outgoing(satisfies, "shop@store::Cart").size(), 1u);
  EXPECT_EQ(facts.to(*facts.outgoing(satisfies, "shop@store::Cart").begin()), "REQ-00001-1");
  EXPECT_EQ(facts.findings(), model.findings().size() + model.coverage().size());
  bool unrealised = false;
  bool unknown = false;
  for (std::uint32_t f = 0; f < facts.findings(); ++f) {
    if (facts.subject(f).empty()) {
      EXPECT_TRUE(facts.boundKeys(f).empty());  // the annotation's finding is about no entity
      unknown = unknown || facts.code(f) == "W-ANNOTATION-UNKNOWN";
      continue;
    }
    EXPECT_EQ(facts.boundKeys(f), std::vector<std::string_view>{facts.subject(f)});
    unrealised = unrealised || (facts.code(f) == "W-REQ-UNREALISED" && facts.subject(f) == "REQ-00002-1");
  }
  EXPECT_TRUE(unrealised);
  EXPECT_TRUE(unknown);
  EXPECT_EQ(facts.frame().tool, "driftspec");
  EXPECT_EQ(facts.frame().engine, metamodel.version());
  EXPECT_TRUE(facts.frame().revision.empty());  // ds reads files; the revision is whoever read them from a history
  EXPECT_EQ(facts.frame().roots, std::vector<std::string>{"design"});
}

/// A sequence keeps its children in the order written: m0 to m11 as the messages are written, where their ids sort m0,
/// m1, m10, m11, m2 (REQ-01307-1).
TEST_F(TestFactsExport, ASequencesMessagesComeInTheOrderWritten) {
  const std::uint32_t sequence = facts.entityOf("shop@store::Cart::total::sequence");
  ASSERT_NE(sequence, FactBase::none());
  EXPECT_EQ(facts.childrenOf(facts.kindOf(sequence)), Containment::Ordered);
  std::vector<std::string> messages;
  for (const std::uint32_t c : facts.children(sequence)) {
    if (facts.kindName(facts.kindOf(c)) == "message") messages.emplace_back(facts.key(c));
  }
  ASSERT_EQ(messages.size(), 12u);
  for (int i = 0; i < 12; ++i) EXPECT_EQ(messages[i], "shop@store::Cart::total::sequence::m" + std::to_string(i));
}

/// What the metamodel says of each word reaches the facts: a class is static and keyed, a sequence dynamic and
/// ordered; calls is made by the checker and satisfies is written; a message's type is derived, an attribute's is
/// written; a title is prose and the place an entity is written cosmetic (REQ-01307-1).
TEST_F(TestFactsExport, TheMetamodelSaysWhatIsDerivedOrderedAndProse) {
  const std::uint32_t cls = facts.kindNamed("class");
  EXPECT_EQ(facts.perspectiveOf(cls), Perspective::Static);
  EXPECT_EQ(facts.childrenOf(cls), Containment::Keyed);
  EXPECT_EQ(facts.perspectiveOf(facts.kindNamed("sequence")), Perspective::Dynamic);
  EXPECT_EQ(facts.perspectiveOf(facts.kindNamed("rule")), Perspective::Logic);
  EXPECT_EQ(facts.perspectiveOf(facts.kindNamed("diagram")), Perspective::View);
  EXPECT_EQ(facts.childrenOf(facts.kindNamed("diagram")), Containment::Ordered);
  EXPECT_TRUE(facts.derived(facts.relationKindNamed("calls")));
  EXPECT_FALSE(facts.derived(facts.relationKindNamed("satisfies")));
  EXPECT_EQ(facts.classOf(facts.fieldNamed("message", "type")), FieldClass::Derived);
  EXPECT_EQ(facts.classOf(facts.fieldNamed("attribute", "type")), FieldClass::Semantic);
  EXPECT_EQ(facts.classOf(facts.fieldNamed("requirement", "title")), FieldClass::Prose);
  EXPECT_EQ(facts.classOf(facts.fieldNamed("class", "@location")), FieldClass::Cosmetic);
  const std::uint32_t calls = facts.relationKindNamed("calls");
  EXPECT_EQ(facts.incoming(calls, "shop@store::Cart::add").size(), 12u);
}

/// A capture (@contains, DS-950) is no containment: the model's tree leaves it out, so the facts write it as its own
/// relation kind, captures, and a reader of the facts alone builds the tree the model has (DS-1205). What the
/// deployment nests is contains as before.
class TestFactsExportCaptures : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
};

TEST_F(TestFactsExportCaptures, ACaptureIsWrittenAsCapturesNotContains) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("core.ds",
                                     "package core {\n  module memory {\n    class Region { }\n  }\n"
                                     "  deployment libcore {\n    kind: library\n    @contains core@memory\n"
                                     "    module text {\n      class Lines { }\n    }\n  }\n}\n");
  ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  binder.bind(file);
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  std::string deployment;
  for (const auto& pair : model.entities())
    if (pair.second.kind == drift::ds::model::Kind::Deployment) deployment = pair.first;
  ASSERT_FALSE(deployment.empty());
  FactBase facts;
  drift::ds::exporter::FactsExport(metamodel).fill(model, {"design"}, facts);
  const std::uint32_t captures = facts.relationKindNamed("captures");
  const std::uint32_t contains = facts.relationKindNamed("contains");
  ASSERT_NE(captures, FactBase::none());
  EXPECT_FALSE(facts.derived(captures));
  std::vector<std::string> captured, held;
  for (const std::uint32_t r : facts.outgoing(captures, deployment)) captured.emplace_back(facts.to(r));
  for (const std::uint32_t r : facts.outgoing(contains, deployment)) held.emplace_back(facts.to(r));
  EXPECT_EQ(captured, std::vector<std::string>{"core@memory"});
  EXPECT_EQ(std::count(held.begin(), held.end(), "core@memory"), 0);  // not contains as well
  EXPECT_FALSE(held.empty());                                         // what it nests is contains, as before
}

/// An operation's parameters and a message's arguments are each a field a position, as the model holds them: a comma
/// inside an item, a string "f(g(a, b))" or a type dict[str, int], cuts none, and the joined params and args stay (DS-1206).
class TestFactsExportPositions : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
};

TEST_F(TestFactsExportPositions, EachParameterAndArgumentIsItsOwnField) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("shop.ds",
                                     "package shop {\n  module store {\n"
                                     "    class Cart {\n      + put(prices: dict[str, int], n: int) -> int\n"
                                     "      + total() -> int\n    }\n"
                                     "    sequence Cart::total {\n        -> put(\"f(g(a, b))\", 2)\n    }\n  }\n}\n");
  ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  binder.bind(file);
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  FactBase facts;
  drift::ds::exporter::FactsExport(metamodel).fill(model, {"design"}, facts);  // sealed by fill
  const std::uint32_t put = facts.entityOf("shop@store::Cart::put");
  ASSERT_NE(put, FactBase::none());
  EXPECT_EQ(facts.valueOf(put, "@param.0").value_or(""), "prices");
  EXPECT_EQ(facts.valueOf(put, "@param.1").value_or(""), "n");
  EXPECT_FALSE(facts.valueOf(put, "@param.2").has_value());
  EXPECT_EQ(facts.valueOf(put, "params").value_or(""), "prices: dict[str, int], n: int");  // the joined text stays
  std::uint32_t message = FactBase::none();
  for (const std::uint32_t r : facts.incoming(facts.relationKindNamed("calls"), "shop@store::Cart::put"))
    message = facts.entityOf(facts.from(r));
  ASSERT_NE(message, FactBase::none());
  EXPECT_EQ(facts.valueOf(message, "@arg.0").value_or(""), "\"f(g(a, b))\"");
  EXPECT_EQ(facts.valueOf(message, "@arg.1").value_or(""), "2");
  EXPECT_FALSE(facts.valueOf(message, "@arg.2").has_value());
  EXPECT_EQ(facts.valueOf(message, "args").value_or(""), "\"f(g(a, b))\", 2");
  EXPECT_EQ(facts.classOf(facts.fieldOf(facts.kindOf(put), "@param.0")), FieldClass::Restated);
}

}  // namespace
