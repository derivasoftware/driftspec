// @verifies VER-00127-2
#include <gtest/gtest.h>

#include <cstdint>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <optional>
#include <sstream>
#include <string>

#include "Budget.hpp"
#include "drift/ds/api/Workspace.hpp"

namespace {

/// What escapes an operation, asked of a loaded workspace (REQ-00104-1): the texts go in, and the
/// answer is read on the operation as any reader of the model reads it.
class TestFailureEscapes : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  static std::string field(const drift::ds::api::Workspace& ws, const std::string& id, const std::string& name) {
    const auto entity = nlohmann::json::parse(ws.find(id));
    if (!entity.is_object() || !entity["fields"].contains(name)) return "";
    return entity["fields"][name].get<std::string>();
  }

  static std::string design(const std::string& behaviours) {
    return "package p {\n  module m {\n    class A {\n      - b: B\n      + run() -> int\n    }\n"
           "    class B {\n      - a: A\n      + walk() -> int\n    }\n" +
           behaviours + "  }\n}\n";
  }
};

TEST_F(TestFailureEscapes, AFailureInsideAnAttemptThatHandlesItEscapesNothing) {
  const drift::ds::api::Workspace ws = drift::ds::api::Workspace::madeFor(
      metamodel,
      {{"a.ds", design("    sequence A::run {\n      attempt {\n        fail Busy\n      } on Busy {\n        return 0\n      }\n"
                       "      return 1\n    }\n")}});
  EXPECT_EQ(field(ws, "p@m::A::run", "escapes"), "");
}

TEST_F(TestFailureEscapes, AHandlersOwnFailureIsNotHandledByTheAttemptThatHoldsIt) {
  const drift::ds::api::Workspace ws = drift::ds::api::Workspace::madeFor(
      metamodel,
      {{"a.ds", design("    sequence A::run {\n      attempt {\n        fail Busy\n      } on Busy {\n        fail Busy\n      }\n"
                       "      return 1\n    }\n")}});
  EXPECT_EQ(field(ws, "p@m::A::run", "escapes"), "Busy");  // raised again from its handler: it goes on
}

TEST_F(TestFailureEscapes, CallsThatCallEachOtherEndWithWhatEitherLetsEscape) {
  const drift::ds::api::Workspace ws = drift::ds::api::Workspace::madeFor(
      metamodel, {{"a.ds", design("    sequence A::run {\n      self -> b.walk() -> n\n      opt it is lost / lost {\n        "
                                  "fail Lost\n      }\n      return n\n    }\n"
                                  "    sequence B::walk {\n      self -> a.run() -> n\n      return n\n    }\n")}});
  EXPECT_EQ(field(ws, "p@m::A::run", "escapes"), "Lost");
  EXPECT_EQ(field(ws, "p@m::B::walk", "escapes"), "Lost");
  EXPECT_EQ(field(ws, "p@m::B::walk", "escape.Lost"), "p@m::B::walk -> p@m::A::run from p@m::A::run::sequence/lost");
}

// A chain of 150 calls, each operation calling the next and the last failing (REQ-00111-1, VER-01441-1): written so
// that each pass carries the failure up one call, 150 passes; each message is read once for all of them, not once a
// pass (DS-885). Budget: half again the measure, Release (CST-00001-4).
constexpr std::uint64_t kCallChainBudget = 160'000'000;  // measured 105.3 million; ds check of this chain: 504 million before DS-885

// @verifies VER-01441-1
TEST_F(TestFailureEscapes, AFailureUpAChainOfCallsIsReadOnceForEveryPass) {
#ifdef DS_EVIDENCE_BUILD
  GTEST_SKIP() << "the evidence build counts no budget; cpp-test counts it";
#endif
  constexpr int kLinks = 150;
  const auto name = [](int i) {
    std::ostringstream out;
    out << "C" << std::setw(3) << std::setfill('0') << i;
    return out.str();
  };
  std::ostringstream ws;
  ws << "package p {\n  module m {\n";
  for (int i = 0; i < kLinks; ++i) {
    ws << "    class " << name(i) << " {\n";
    if (i + 1 < kLinks) ws << "      - next: " << name(i + 1) << "\n";
    ws << "      + run() -> int\n    }\n    sequence " << name(i) << "::run {\n";
    ws << (i + 1 < kLinks ? "      self -> next.run() -> n\n      return n\n" : "      fail Lost\n");
    ws << "    }\n";
  }
  ws << "  }\n}\n";
  const std::string text = ws.str();
  std::optional<drift::ds::api::Workspace> loaded;
  const drift::ds::test::BudgetCount run =
      drift::ds::test::Budget::count([&] { loaded.emplace(drift::ds::api::Workspace::madeFor(metamodel, {{"a.ds", text}})); });
  EXPECT_EQ(field(*loaded, "p@m::C000::run", "escapes"), "Lost");
  EXPECT_EQ(field(*loaded, "p@m::C148::run", "escape.Lost"), "p@m::C148::run -> p@m::C149::run from p@m::C149::run::sequence");
  EXPECT_LT(run.seconds, drift::ds::test::Budget::kHangSeconds) << "hung: " << run.seconds << " s";
  if (const std::string why = drift::ds::test::Budget::whyNot(run); !why.empty()) GTEST_SKIP() << why;
  RecordProperty("instructions", std::to_string(run.instructions));
  EXPECT_LT(run.instructions, kCallChainBudget) << "a chain of 150 calls executed " << run.instructions << " instructions";
}

}  // namespace
