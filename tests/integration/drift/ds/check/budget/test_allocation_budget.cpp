#include <gtest/gtest.h>
#include <unistd.h>

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <new>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

// Every allocation of this test's process is counted: this executable is its own (a directory of its own), so the
// counting allocator touches no other test (CST-00021-2).
namespace {
std::atomic<std::size_t> allocations{0};
}  // namespace

void* operator new(std::size_t size) {
  allocations.fetch_add(1, std::memory_order_relaxed);
  if (void* p = std::malloc(size ? size : 1)) return p;
  throw std::bad_alloc();
}
// the nothrow form too: the standard library allocates with it (a stable sort's buffer) and frees through the plain
// delete, so replacing one form and not the other pairs a sanitizer's allocation with this free (DS-736)
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
  allocations.fetch_add(1, std::memory_order_relaxed);
  return std::malloc(size ? size : 1);
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }

namespace {

constexpr std::size_t kPerEntity = 230;    // allocations a check may make per entity of its model (CST-00021-2)
constexpr std::size_t kWithoutRules = 45;  // and per entity of a large design with no rules of its own (CST-00733-1)
constexpr std::size_t kStart = 2'000;      // and once, for the engine's start, whatever the workspace

/// Checking a workspace allocates within a budget per entity of its model (CST-00021-2): over DriftSpec's own design,
/// whose rules make it the heaviest per entity, the examples and every corpus.
class TestAllocationBudget : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;  // made before the count, as the engine makes it once (DS-341)

  /// The allocations of reading, binding and checking one workspace, and the entities its model holds.
  std::pair<std::size_t, std::size_t> checked(const std::string& dir) const {
    const std::size_t before = allocations.load();
    std::size_t entities = 0;
    {
      drift::ds::model::Model model{metamodel};
      drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
      drift::ds::bind::Binder binder(model, metamodel);
      for (const auto& f : parser.parseDirectory(dir)) binder.bind(f);
      drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
      entities = model.entities().size();
    }
    return {allocations.load() - before, entities};
  }

  static std::vector<std::string> workspaces() {
    std::vector<std::string> out{std::string(DRIFTSPEC_SOURCE_DIR) + "/design"};
    for (const char* root : {DRIFTSPEC_EXAMPLES_DIR, DRIFTSPEC_CORPUS_DIR})
      for (const auto& d : std::filesystem::directory_iterator(root))
        if (d.is_directory()) out.push_back(d.path().string());
    return out;
  }
};

TEST_F(TestAllocationBudget, ACheckAllocatesWithinItsBudgetPerEntity) {
  for (const auto& dir : workspaces()) {
    const auto [made, entities] = checked(dir);
    EXPECT_LE(made, kPerEntity * entities + kStart) << dir << ": " << made << " allocations for " << entities << " entities";
  }
}

TEST_F(TestAllocationBudget, ALargeDesignWithoutRulesAllocatesWithinItsBudgetPerEntity) {
  // 3,200 classes of members in packages and modules, each related to others: no rule, so what is left is parse, bind
  // and link
  const auto dir = std::filesystem::temp_directory_path() / ("ds-budget-" + std::to_string(::getpid()));
  std::filesystem::create_directories(dir);
  {
    std::ofstream out(dir / "large.ds");
    out << "package synth {\n";
    for (int c = 0; c < 3200; ++c) {
      if (c % 400 == 0) out << "  package p" << c / 400 << " {\n";
      if (c % 40 == 0) out << "    module m" << c / 40 << " {\n";
      out << "      class K" << c;
      if (c % 40 > 0) out << " : K" << c - 1;
      out << " {\n        + id: int\n        + name: std::string\n        + run(n: int) -> int\n        + describe() -> std::string\n";
      if (c % 40 == 0) out << "        - refs near: K" << c + 1 << "\n";
      out << "      }\n";
      if (c % 40 == 39) out << "    }\n";
      if (c % 400 == 399) out << "  }\n";
    }
    out << "}\n";
  }
  const auto [made, entities] = checked(dir.string());
  std::filesystem::remove_all(dir);
  EXPECT_GT(entities, 16'000u);  // the classes and their members were read
  EXPECT_LE(made, kWithoutRules * entities + kStart) << made << " allocations for " << entities << " entities";
}

}  // namespace
