#include <gtest/gtest.h>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid  // a folder of this process's own (DS-915)
#else
#include <unistd.h>
#endif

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
std::atomic<std::ptrdiff_t> live{0};  // blocks held now, and the most held at once (REQ-00757-1)
std::atomic<std::ptrdiff_t> most{0};

void* counted(void* p) {
  if (p) {
    const std::ptrdiff_t now = live.fetch_add(1, std::memory_order_relaxed) + 1;
    if (now > most.load(std::memory_order_relaxed)) most.store(now, std::memory_order_relaxed);
  }
  return p;
}

void released(void* p) {
  if (p) live.fetch_sub(1, std::memory_order_relaxed);
  std::free(p);
}
}  // namespace

void* operator new(std::size_t size) {
  allocations.fetch_add(1, std::memory_order_relaxed);
  if (void* p = counted(std::malloc(size ? size : 1))) return p;
  throw std::bad_alloc();
}
// the nothrow form too: the standard library allocates with it (a stable sort's buffer) and frees through the plain
// delete, so replacing one form and not the other pairs a sanitizer's allocation with this free (DS-736)
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
  allocations.fetch_add(1, std::memory_order_relaxed);
  return counted(std::malloc(size ? size : 1));
}
void operator delete(void* p) noexcept { released(p); }
void operator delete(void* p, std::size_t) noexcept { released(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { released(p); }

namespace {

constexpr std::size_t kPerEntity = 230;  // allocations a check may make per entity of its model (CST-00021-2)
// and per entity of a large design with no rules of its own (CST-00733-2): 45 with libstdc++ and libc++; Microsoft's
// library allocates more for the same model (its containers allocate when they are made), 48.7 measured (DS-915)
#if defined(_MSVC_STL_VERSION)
constexpr std::size_t kWithoutRules = 50;
#else
constexpr std::size_t kWithoutRules = 45;
#endif
constexpr std::size_t kStart = 2'000;  // and once, for the engine's start, whatever the workspace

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
  const auto dir = std::filesystem::temp_directory_path() / ("ds-budget-" + std::to_string(getpid()));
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

// A rule over two ranges holds the pairs that break it, and no others (REQ-00757-1): 300 classes make 90,000 pairs.
TEST_F(TestAllocationBudget, ARuleOverTwoRangesHoldsOnlyThePairsThatBreakIt) {
  const auto heldAtOnce = [this](const std::string& rule) {
    const auto dir = std::filesystem::temp_directory_path() / ("ds-pairs-" + std::to_string(getpid()));
    std::filesystem::create_directories(dir);
    {
      std::ofstream out(dir / "pairs.ds");
      out << "package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n";
      for (int c = 0; c < 300; ++c) out << "    class C" << c << " { }\n";
      out << "    rule unique {\n      title: no two share a name\n      @requirement REQ-00001-1\n" << rule << "    }\n  }\n}\n";
    }
    checked(dir.string());  // once for what is made once
    const std::ptrdiff_t before = live.load();
    most.store(before);
    checked(dir.string());
    std::filesystem::remove_all(dir);
    return most.load() - before;
  };
  const std::ptrdiff_t pairs = heldAtOnce("      for class c in p, class d in p\n      where c != d\n      never name(c) = name(d)\n");
  const std::ptrdiff_t alone = heldAtOnce("      for class c in p\n      never name(c) = \"none\"\n");
  EXPECT_LT(pairs, alone + 5'000) << pairs << " blocks held at once, " << alone << " with a rule over one range";
}

}  // namespace
