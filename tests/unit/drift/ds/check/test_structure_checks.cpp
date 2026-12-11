// E-INHERITANCE-CYCLE of classes, generated from the driftspec domain (DS-596): StructureChecks::run over a workspace
// bound and checked here, so its bases are linked, as StructureCheck runs it, and what it needs to run.
#include <gtest/gtest.h>

#include <set>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Context.hpp"
#include "drift/ds/check/StructureChecks.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The messages StructureChecks::run says, in the order it says them, over a workspace written here.
std::vector<std::string> said(const std::string& text) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("a.ds", text);
  EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  binder.bind(file);
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());  // links: a base resolved is related
  const drift::ds::check::Context context(model, metamodel);
  std::vector<drift::core::finding::Finding> out;
  drift::ds::check::StructureChecks::run(context, out);
  std::vector<std::string> messages;
  for (const auto& f : out) messages.push_back(f.message);
  return messages;
}

}  // namespace

TEST(TestStructureChecks, ACycleIsSaidFromWhereTheWalkEntersItNotFromItsFirstId) {
  // the walk starts at Entry, the first id with an edge, and enters the cycle at Yoke (DS-1051's order, as ds's)
  EXPECT_EQ(said("package p {\n  module m {\n    class Entry : Yoke {\n    }\n    class Yoke : Xray {\n    }\n"
                 "    class Xray : Yoke {\n    }\n  }\n}\n"),
            (std::vector<std::string>{"a cycle: p@m::Yoke derives from p@m::Xray derives from p@m::Yoke"}));
}

TEST(TestStructureChecks, AClassWithNoCycleIsNoFinding) {
  EXPECT_TRUE(said("package p {\n  module m {\n    class A : B {\n    }\n    class B {\n    }\n  }\n}\n").empty());
}

TEST(TestStructureChecks, ADataclassWithAnAbstractMethodIsSaidAndAClassWithOneIsNot) {
  // E-DATACLASS-ABSTRACT, said while binding before (DS-596): a value type has no abstract methods
  EXPECT_EQ(said("package p {\n  module m {\n    dataclass Value {\n      + abstract size() -> int\n      + kept() -> int\n    }\n"
                 "    class Shape {\n      + abstract area() -> float\n    }\n  }\n}\n"),
            (std::vector<std::string>{"p@m::Value is a dataclass: a value type has no abstract methods (size)"}));
}

TEST(TestStructureChecks, AnOperationWithOnlyAScenarioWrittenApartOrNothingHasNoBehaviour) {
  // DS-1110, the operations of tests/identity/probe-op
  const auto messages = said(R"(package p {
  interface shop {
    kind: cli
    operation sell(item: int) -> int
    operation refund(item: int) -> int
    operation both(item: int) -> int
    operation field(item: int) -> int
    operation bare(item: int) -> int
    operation pick(item: int) -> int
    operation pick(item: int, many: int) -> int
  }
  sequence shop::sell {
    -> log(item)
  }
  sequence shop::refund / out-of-stock {
    -> log(item)
  }
  sequence shop::both {
    -> log(item)
  }
  sequence shop::both / empty {
    -> log(item)
  }
  sequence shop::pick(int, int) {
    -> log(item)
  }
  sequence shop::field {
    scenario: late
    -> log(item)
  }
}
)");
  std::set<std::string> unhandled;
  const std::string tail = " has no sequence that says how it is handled";
  for (const auto& m : messages)
    if (m.size() > tail.size() && m.compare(m.size() - tail.size(), tail.size(), tail) == 0)
      unhandled.insert(m.substr(0, m.size() - tail.size()));
  EXPECT_EQ(unhandled, (std::set<std::string>{"p@shop::refund", "p@shop::field", "p@shop::bare", "p@shop::pick(int)"}));
}

TEST(TestStructureChecks, ItNeedsTheLinkerThatRelatesABaseItResolves) {
  EXPECT_EQ(drift::ds::check::StructureChecks::needs(), (std::vector<std::string>{"linker"}));
}
