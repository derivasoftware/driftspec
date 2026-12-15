// VER-01656-1 (DS-1184, REQ-01656-1): what the checks driftdomain generates cost inside ds, the host they run in,
// under CST-00001-3.
// Over CST-00001-3's workspace of a hundred classes, and the same shape at two hundred, the model is read, bound and
// checked once; then the generated classes' run(), every class tools/regenerate.py generates, is counted alone over
// that checked model with prueba's instruction counter (Budget). What it counts is the generated code and nothing
// of the document, the parse or the binding around it (coherence audit 2026-12-15, finding 2). DriftSpec's own design
// is counted too and reported, not held to a budget. Without the counter, or off a Release build, it runs the checks
// and skips naming why.
#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "Budget.hpp"
#include "drift/core/finding/Finding.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/ArtefactChecks.hpp"
#include "drift/ds/check/BehaviourChecks.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Context.hpp"
#include "drift/ds/check/DiagramChecks.hpp"
#include "drift/ds/check/FieldChecks.hpp"
#include "drift/ds/check/FieldValueChecks.hpp"
#include "drift/ds/check/LanguageChecks.hpp"
#include "drift/ds/check/RuleChecks.hpp"
#include "drift/ds/check/StructureChecks.hpp"
#include "drift/ds/check/UseCaseChecks.hpp"
#include "drift/ds/check/WalkthroughChecks.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using drift::ds::test::Budget;
using drift::ds::test::BudgetCount;

class TestGeneratedChecksBudget : public ::testing::Test {
 protected:
  /// The generated checks' budget over a hundred classes, in instructions of a Release build: half again what they
  /// executed on a development machine, the margin CST-00001-3's budgets take (DS-1184, 2026-12-15, i5 hybrid laptop:
  /// 1.28 million at a hundred classes, 2.67 million at two hundred, 20.0 million on DriftSpec's design; the whole
  /// ds check of the hundred classes is 32.8 million, so the generated checks are about four percent of it).
  static constexpr std::uint64_t kBudget = 2'000'000;

  const drift::ds::model::Metamodel metamodel;  // made before the count, as the engine makes it once (DS-341)

  /// CST-00001-3's workspace, the one TestQualification draws, at `n` classes: each inherits from a third of its
  /// index, owns the next, has an operation returning the seventh after it, and every tenth a behaviour; a class
  /// diagram of all and a sequence diagram of the first behaviour.
  static std::string workspace(const std::string& name, int n) {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / ("ds-generated-budget-" + name);
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    std::ofstream ws(dir / "big.ds");
    ws << "package big {\n  module m {\n";
    for (int i = 0; i < n; ++i) {
      ws << "    class C" << i << (i > 0 ? " : C" + std::to_string((i - 1) / 3) : "") << " {\n      - owns next: C" << (i + 1) % n
         << "\n      + run(a: int) -> C" << (i + 7) % n << "\n    }\n";
      if (i % 10 == 0) ws << "    sequence C" << i << "::run {\n      self -> next.run(a)\n    }\n";
    }
    ws << "  }\n}\ndiagram CL_Big {\n  kind: class\n  include: big@*\n}\n";
    ws << "diagram SEQ_Run {\n  kind: sequence\n  include: big@m::C0::run\n  depth: *\n}\n";
    return dir.string();
  }

  /// The generated checks' instructions over the workspace in `dir`, read, bound and checked first, uncounted.
  BudgetCount generated(const std::string& dir) const {
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(dir)) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    drift::ds::check::Context context(model, metamodel);
    context.reset(binder.notes());
    std::vector<drift::core::finding::Finding> out;
    return Budget::count([&] {
      using namespace drift::ds::check;
      ArtefactChecks::run(context, out);
      RuleChecks::run(context, out);
      DiagramChecks::run(context, out);
      WalkthroughChecks::run(context, out);
      UseCaseChecks::run(context, out);
      BehaviourChecks::run(context, out);
      LanguageChecks::run(context, out);
      StructureChecks::run(context, out);
      FieldChecks::run(context, out);
      FieldValueChecks::run(context, out);
    });
  }
};

}  // namespace

TEST_F(TestGeneratedChecksBudget, TheGeneratedChecksOfAHundredClassesKeepTheirBudgetAndGrowLinearly) {
#ifdef DS_EVIDENCE_BUILD
  GTEST_SKIP() << "the evidence build counts no budget; cpp-test counts it";
#endif
  const BudgetCount one = generated(workspace("100", 100));
  const BudgetCount two = generated(workspace("200", 200));
  ASSERT_LT(one.seconds, Budget::kHangSeconds) << "the generated checks of a hundred classes hung";
  ASSERT_LT(two.seconds, Budget::kHangSeconds) << "the generated checks of two hundred classes hung";
  if (const std::string why = Budget::whyNot(one); !why.empty()) GTEST_SKIP() << why;
  RecordProperty("instructions_100", std::to_string(one.instructions));
  RecordProperty("instructions_200", std::to_string(two.instructions));
  std::cout << "generated checks: " << one.instructions << " instructions at 100 classes, " << two.instructions << " at 200\n";
  EXPECT_LT(one.instructions, kBudget) << "the generated checks of a hundred classes";
  EXPECT_LT(static_cast<double>(two.instructions), std::pow(2.0, 1.5) * static_cast<double>(one.instructions))
      << "doubling the classes grew the generated checks' instructions superlinearly";
}

TEST_F(TestGeneratedChecksBudget, TheGeneratedChecksOfDriftSpecsOwnDesignAreCountedAndReported) {
#ifdef DS_EVIDENCE_BUILD
  GTEST_SKIP() << "the evidence build counts no budget; cpp-test counts it";
#endif
  const BudgetCount design = generated(std::string(DRIFTSPEC_SOURCE_DIR) + "/design");
  ASSERT_LT(design.seconds, Budget::kHangSeconds) << "the generated checks of DriftSpec's design hung";
  if (const std::string why = Budget::whyNot(design); !why.empty()) GTEST_SKIP() << why;
  RecordProperty("instructions_design", std::to_string(design.instructions));
  std::cout << "generated checks: " << design.instructions << " instructions on DriftSpec's design\n";
}
