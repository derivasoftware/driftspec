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
  // DS-1110, the operations of tests/probes/probe-op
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

TEST(TestStructureChecks, AMethodWhoseSignatureDiffersFromItsRealisedOperationIsSaidItsOwnOrItsNearestBases) {
  // DS-958: W-INTERFACE-SIGNATURE, generated; the cases of tests/probes/probe-interface-signature in small: a type that
  // differs, a qualified name of the same type, a base's method, two overloads (none is the declaration), one undeclared
  const auto messages = said(R"(package p {
  interface keeper {
    kind: library
    operation feed(animal: std::string) -> void
    operation weigh(animal: Animal) -> double
    operation clean(cage: int)
  }
  module m {
    class Animal {
      + name: std::string
    }
    class Keeper {
      @interface keeper
      + feed(animal: int) -> void
      + weigh(animal: p::m::Animal) -> double
    }
    class Base {
      + clean(cage: std::string)
    }
    class Derived : Base {
      @interface keeper
    }
    class Overloaded {
      @interface keeper
      + feed(animal: int) -> void
      + feed(animal: int, extra: bool) -> void
    }
  }
}
)");
  std::set<std::string> differ;
  for (const auto& m : messages)
    if (m.find(" realises, takes and gives ") != std::string::npos) differ.insert(m);
  EXPECT_EQ(differ,
            (std::set<std::string>{"p@m::Keeper::feed takes and gives (int) -> void, and p@keeper::feed, which p@m::Keeper realises, takes "
                                   "and gives (string) -> void",
                                   "p@m::Base::clean takes and gives (string) -> , and p@keeper::clean, which p@m::Derived realises, takes "
                                   "and gives (int) -> "}));
}

TEST(TestStructureChecks, ItNeedsTheLinkerThatRelatesABaseItResolves) {
  EXPECT_EQ(drift::ds::check::StructureChecks::needs(), (std::vector<std::string>{"linker"}));
}

// DS-1379: `where c is dataclass`, `never m is abstract`; the check it comes from said `where c.dataclass` in its for
// and `never m.abstract`. Each flag alone is no finding.
TEST(TestStructureChecks, EachAbstractMethodOfADataclassIsFound) {
  EXPECT_EQ(said("package p {\n  module m {\n    dataclass Value {\n      + abstract size() -> int\n      + abstract area() -> int\n"
                 "    }\n  }\n}\n"),
            (std::vector<std::string>{"p@m::Value is a dataclass: a value type has no abstract methods (size)",
                                      "p@m::Value is a dataclass: a value type has no abstract methods (area)"}));
}

TEST(TestStructureChecks, AnAbstractMethodOfAClassAndAConcreteOneOfADataclassAreNotFound) {
  EXPECT_TRUE(said("package p {\n  module m {\n    dataclass Value {\n      + size() -> int\n    }\n"
                   "    class Shape {\n      + abstract area() -> float\n    }\n  }\n}\n")
                  .empty());
}
