// @verifies VER-00072-3
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// Six small defects (DS-224), each held to the requirement that owns it.
class TestAuditDefects : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  bool parsed = true;

  void load(const std::string& text) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("a.ds", text);
    parsed = !file.hasSyntaxErrors;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  std::vector<std::string> said(const std::string& code) const {
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == code) out.push_back(f.message);
    return out;
  }
};

// @verifies VER-00104-2
TEST_F(TestAuditDefects, ARuleOfAnAttributeIsNamedUnderTheAttribute) {
  load(
      "package shop {\n"
      "  requirement REQ-00001-1: Amounts shall be positive\n"
      "  module store {\n"
      "    class Cart {\n"
      "      - cents: int {\n"
      "        rule positive {\n"
      "          @requirement REQ-00001-1\n"
      "          for class c in shop@store\n"
      "          holds c in shop@store\n"
      "        }\n"
      "      }\n"
      "      - items: int {\n"
      "        rule positive {\n"
      "          @requirement REQ-00001-1\n"
      "          for class c in shop@store\n"
      "          holds c in shop@store\n"
      "        }\n"
      "      }\n"
      "    }\n"
      "  }\n"
      "}\n");
  EXPECT_TRUE(said("E-DUPLICATE-IDENTITY").empty());
  EXPECT_NE(model.find("shop@store::Cart::cents::positive"), nullptr);
  EXPECT_NE(model.find("shop@store::Cart::items::positive"), nullptr);
}

// @verifies VER-00017-2
TEST_F(TestAuditDefects, ABareNameFindsTheClassBesideItBeforeARootPackageOfItsName) {
  load(
      "package Cart {\n"
      "  module store {\n"
      "    class Cart {\n"
      "      + total() -> int\n"
      "    }\n"
      "    class Shop {\n"
      "      - cart: Cart\n"
      "      + open() -> none\n"
      "    }\n"
      "    sequence Shop::open {\n"
      "      self -> cart.total() -> t\n"
      "    }\n"
      "  }\n"
      "}\n");
  EXPECT_TRUE(model.findings().empty()) << model.findings().front().message;
}

// @verifies VER-00029-2
TEST_F(TestAuditDefects, ASlashFollowedByTextStaysInTheProseOfACondition) {
  load(
      "package shop {\n"
      "  module store {\n"
      "    class Cart {\n"
      "      + add(item: string) -> bool\n"
      "    }\n"
      "    sequence Cart::add {\n"
      "      opt the path is /tmp or the ratio a/b is low / odd {\n"
      "        return false\n"
      "      }\n"
      "      return true\n"
      "    }\n"
      "  }\n"
      "}\n");
  EXPECT_TRUE(parsed);
  bool named = false;
  for (const auto& pair : model.entities())
    named = named || (pair.second.kind == drift::ds::model::Kind::Frame && pair.second.field("scenario") == "odd" &&
                      pair.second.field("condition") == "the path is /tmp or the ratio a/b is low");
  EXPECT_TRUE(named);
}

TEST_F(TestAuditDefects, AnAttributeThatOwnsAnInterfaceIsToldToWriteRefs) {
  load(
      "package shop {\n"
      "  interface orders {\n"
      "    kind: library\n"
      "    operation find(id: string) -> string\n"
      "  }\n"
      "  module web {\n"
      "    class Page {\n"
      "      - api: shop@orders\n"
      "    }\n"
      "  }\n"
      "}\n");
  const auto kind = said("E-RELATION-KIND");
  ASSERT_EQ(kind.size(), 1u);
  EXPECT_NE(kind[0].find("write - refs api"), std::string::npos);
}

// DS-619: a star selects many, in a diagram or a rule; written as a base, `: *` related nothing and said
// nothing, and `: p@m::*` said the class inherits the module. Both are E-RELATION-KIND, naming the star
TEST_F(TestAuditDefects, AStarWrittenAsABaseIsToldABaseIsOneClass) {
  load(
      "package p {\n"
      "  module m {\n"
      "    class B { }\n"
      "    class A : * { }\n"
      "    class C : p@m::* { }\n"
      "  }\n"
      "}\n");
  ASSERT_TRUE(parsed);
  const auto kind = said("E-RELATION-KIND");
  ASSERT_EQ(kind.size(), 2u);
  EXPECT_NE(kind[0].find("p@m::A names * as its base: a star selects many"), std::string::npos) << kind[0];
  EXPECT_NE(kind[1].find("p@m::C names p@m::* as its base"), std::string::npos) << kind[1];
  for (const auto& r : model.index().all()) EXPECT_NE(r.kind, "inherits") << r.from << " -> " << r.to;
}

// @verifies VER-00068-2
TEST_F(TestAuditDefects, AProtectedMemberIsHiddenFromAClassThatDoesNotDeriveFromIt) {
  load(
      "package shop {\n"
      "  module store {\n"
      "    class Vault {\n"
      "      # secret() -> int\n"
      "    }\n"
      "    class Thief {\n"
      "      - vault: Vault\n"
      "      + steal() -> none\n"
      "    }\n"
      "    sequence Thief::steal {\n"
      "      self -> vault.secret() -> a\n"
      "    }\n"
      "  }\n"
      "}\n");
  const auto hidden = said("W-NOT-VISIBLE");
  ASSERT_EQ(hidden.size(), 1u);
  EXPECT_NE(hidden[0].find("which is protected"), std::string::npos);
}

// @verifies VER-00139-1
TEST_F(TestAuditDefects, AHandlerOfAFailureNoStepRaisesHandlesNothing) {
  load(
      "package shop {\n"
      "  module store {\n"
      "    class Disk {\n"
      "      + read(path: string) -> string fails IoError\n"
      "    }\n"
      "    class Book {\n"
      "      - disk: Disk\n"
      "      + load(path: string) -> string fails nothing\n"
      "    }\n"
      "    sequence Book::load {\n"
      "      attempt {\n"
      "        self -> disk.read(path) -> text\n"
      "      } on IoError {\n"
      "        return \"empty\"\n"
      "      } on IoErorr {\n"
      "        return \"typo\"\n"
      "      }\n"
      "      return text\n"
      "    }\n"
      "  }\n"
      "}\n");
  const auto dead = said("W-HANDLER-UNREACHED");
  ASSERT_EQ(dead.size(), 1u);
  EXPECT_NE(dead[0].find("IoErorr"), std::string::npos);
  EXPECT_TRUE(said("W-FAILURE-UNDECLARED").empty());  // IoError is handled
}

// @verifies VER-00180-1
TEST_F(TestAuditDefects, AMemberNamedAfterABehaviourOfItsHolderIsToldSoAndTheBehaviourKeepsItsIdentity) {
  load(
      "package p {\n"
      "  module m {\n"
      "    class Order {\n"
      "      + state() -> int\n"
      "      + steps: int\n"
      "      + pay() -> none\n"
      "    }\n"
      "    state Order {\n"
      "      initial Open\n"
      "      Open -> Paid on pay\n"
      "    }\n"
      "  }\n"
      "}\n");
  ASSERT_EQ(said("E-NAME-RESERVED").size(), 1U);
  EXPECT_NE(said("E-NAME-RESERVED")[0].find("p@m::Order::state"), std::string::npos);
  EXPECT_TRUE(said("E-DUPLICATE-IDENTITY").empty());  // the state machine is not mistaken for a second declaration
  ASSERT_NE(model.find("p@m::Order::state"), nullptr);
  EXPECT_EQ(model.find("p@m::Order::state")->kind, drift::ds::model::Kind::State);
  EXPECT_EQ(model.findings().size(), 1U);  // nothing else is said
  // with no state machine, a method named state is an ordinary method
  drift::ds::model::Model other{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(other, metamodel);
  binder.bind(parser.parseText("b.ds", "package p {\n  module m {\n    class Gauge {\n      + state() -> int\n    }\n  }\n}\n"));
  drift::ds::check::CheckerFactory::make(other, metamodel)->run(binder.notes());
  EXPECT_TRUE(other.findings().empty());
}

}  // namespace
