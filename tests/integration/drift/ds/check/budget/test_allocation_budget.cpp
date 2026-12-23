// @verifies VER-00424-2
#include <gtest/gtest.h>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid  // a folder of this process's own (DS-915)
#else
#include <unistd.h>
#endif

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <new>
#include <string>
#include <utility>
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

/// Designs made to grow one feature of the language, each linear in its size by construction (gen_sm.py and
/// gen_features.py of the 0.3.1 analysis, DS-925): what grows faster than one of them is the check's.
class GeneratedDesign {
 public:
  /// `text` with each {key} replaced by its value.
  static std::string filled(std::string text, const std::vector<std::pair<std::string, std::string>>& values) {
    for (const auto& [key, value] : values)
      for (std::size_t at = text.find(key); at != std::string::npos; at = text.find(key, at + value.size()))
        text.replace(at, key.size(), value);
    return text;
  }

  /// An artefact's number as written: 00042.
  static std::string numbered(int n) {
    std::string out = std::to_string(n);
    return std::string(out.size() < 5 ? 5 - out.size() : 0, '0') + out;
  }

  /// A design of `n` modules, each with a state machine and the behaviours that call its events, linear in `n` by
  /// construction (gen_sm.py of the 0.3.1 analysis): what grows faster is the check's.
  static std::map<std::string, std::string> stateMachines(int n) {
    std::string net = "package net {\n";
    for (int i = 0; i < n; ++i)
      net += filled(R"(  module link{i} {
    enum Line { Closed, Opening, Open }
    class Link {
      - wanted: bool = false
      - line: Line = Closed
      + connect() -> void
      + opened() -> void
      + disconnect() -> void
    }
    state Link {
      Disconnected if not wanted, line = Closed
      Connecting   if wanted, line = Opening
      Connected    if wanted, line = Open
      Disconnected -> Connecting   on connect
      Connecting   -> Connected    on opened
      Connecting   -> Disconnected on disconnect
      Connected    -> Disconnected on disconnect
    }
    class Session {
      - owns link: Link
      + lifetime() -> int
      + close() -> int
    }
    sequence Session::lifetime {
      self -> link.connect()
      self -> link.opened()
      opt the line drops / dropped {
        self -> link.disconnect()
        return 1
      }
      self -> link.disconnect()
      return 0
    }
    sequence Session::close {
      self -> link.disconnect()
      return 0
    }
  }
)",
                    {{"{i}", std::to_string(i)}});
    std::string diagrams;
    for (int i = 0; i < n; ++i)
      diagrams += filled(
          "diagram CL_Link{i} {\n  kind: class\n  include: net@link{i}\n}\n\n"
          "diagram SEQ_Life{i} {\n  kind: sequence\n  include: net@link{i}::Session::lifetime\n}\n\n",
          {{"{i}", std::to_string(i)}});
    return {{"net.ds", net + "}\n"}, {"diagrams.ds", diagrams}};
  }

  /// A design of `n` use cases, each an operation of one interface and a behaviour that keeps it (gen_features.py
  /// usecases).
  static std::map<std::string, std::string> useCases(int n) {
    std::string cases, ops, seqs, diagrams = "diagram IF_Desk {\n  kind: interface\n  include: app@desk\n}\n\n";
    for (int i = 0; i < n; ++i) {
      const std::vector<std::pair<std::string, std::string>> v{{"{i}", std::to_string(i)}, {"{n}", numbered(i + 1)}};
      cases += filled(
          "  usecase UC-{n}-1 act{i}(x: string) -> int {\n    title: Act {i}\n    status: approved\n"
          "    outcome default: done\n    outcome refused: refused\n  }\n",
          v);
      ops += filled(
          "    operation act{i}(x: string) -> int : UC-{n}-1 {\n      command: tool act{i} <x>\n"
          "      exit 0: default\n      exit 2: refused\n    }\n",
          v);
      seqs += filled(
          "  sequence desk::act{i} {\n    local w: m{i}::Worker\n    self -> w.act(x) -> code\n"
          "    opt it is refused / refused {\n      return 2\n    }\n    return 0\n  }\n"
          "  module m{i} {\n    class Worker {\n      + act(x: string) -> int\n    }\n  }\n",
          v);
      diagrams += filled("diagram REQ_UC{i} {\n  kind: requirement\n  include: UC-{n}-1\n}\n\n", v);
    }
    return {{"app.ds", "package app {\n" + cases + "  interface desk {\n    kind: cli\n" + ops + "  }\n" + seqs + "}\n"},
            {"diagrams.ds", diagrams}};
  }

  /// A design of `n` modules of functions that call down a chain, each with a class, a state machine and a use case,
  /// and `n` diagrams of every kind, the calls, calltree and callers ones among them (gen_features.py diagrams).
  static std::map<std::string, std::string> everyDiagram(int n) {
    std::string mods, cases, ops, diagrams;
    for (int i = 0; i < n; ++i) {
      const std::string next = std::to_string(i + 1 < n ? i + 1 : 0);
      const std::vector<std::pair<std::string, std::string>> v{
          {"{i}", std::to_string(i)},
          {"{n}", numbered(i + 1)},
          {"{next}", next},
          {"{call}", i + 1 < n ? "      -> m" + std::to_string(i + 1) + "::f" + std::to_string(i + 1) + "(n) -> r\n" : ""}};
      mods += filled(R"(  module m{i} {
    class Link {
      - up: bool = false
      + open() -> void
      + close() -> void
    }
    state Link {
      Down if not up
      Up   if up
      Down -> Up on open
      Up -> Down on close
    }
    function f{i}(n: int) -> int
    function g{i}(n: int) -> int
    - function h{i}(n: int) -> int
    sequence f{i} {
      -> g{i}(n) -> a
      opt it fails {
        -> h{i}(n) -> b
      }
{call}      return 0
    }
    sequence g{i} {
      -> h{i}(n) -> c
      return c
    }
    sequence h{i} {
      return 1
    }
  }
)",
                     v);
      cases += filled(
          "  usecase UC-{n}-1 run{i}(n: int) -> int {\n    title: Run {i}\n    status: approved\n"
          "    outcome default: done\n  }\n  requirement SREQ-{n}-1 {\n    title: The system shall run {i}\n"
          "    status: approved\n  }\n",
          v);
      ops += filled("    operation run{i}(n: int) -> int : UC-{n}-1 {\n      command: tool run{i} <n>\n      exit 0: default\n    }\n", v);
      diagrams += filled(R"(diagram CL_{i} {
  kind: class
  include: app@m{i}::*
}

diagram MAP_{i} {
  kind: class
  include: app@m{i}, app@m{next}
  close: module
}

diagram SEQ_{i} {
  kind: sequence
  include: app@m{i}::f{i}
  depth: 3
}

diagram ST_{i} {
  kind: state
  include: app@m{i}::Link
}

diagram TB_{i} {
  kind: table
  for usecase u in app
  where u.title = "Run {i}"
  column usecase: u.id
  column title: u.title
}

diagram REQ_{i} {
  kind: requirement
  include: UC-{n}-1
}

diagram TOUR_{i} {
  kind: tour
  include: app@m{i}::f{i}
  close: module
}

diagram CALLS_{i} {
  kind: calls
  include: app@m{i}::*
}

diagram CALLTREE_{i} {
  kind: calltree
  include: app@m{i}::f{i}
  depth: 3
}

diagram CALLERS_{i} {
  kind: callers
  include: app@m{i}::h{i}
}

)",
                         v);
    }
    diagrams += "diagram IF_Desk {\n  kind: interface\n  include: app@desk\n}\n\n";
    for (int w = 0; w < std::max(1, n / 10); ++w) {
      diagrams += "diagram WALK_" + std::to_string(w) + " {\n  kind: walkthrough\n  title: Part " + std::to_string(w) + "\n";
      for (int i = w * 10; i < std::min(n, w * 10 + 10); ++i)
        diagrams += filled("  step Module {i} {\n    show: CL_{i}\n    focus: app@m{i}::Link\n    text: Module {i}.\n  }\n",
                           {{"{i}", std::to_string(i)}});
      diagrams += "}\n\n";
    }
    return {{"app.ds", "package app {\n" + cases + "  interface desk {\n    kind: cli\n" + ops + "  }\n" + mods + "}\n"},
            {"diagrams.ds", diagrams}};
  }
};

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

// @verifies VER-00737-1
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

/// Designs made to grow one feature of the language, each linear in its size by construction, held to the same budget
/// per entity (DS-925): a check that grows faster than the design, as one did with the product of machines and
/// behaviours, leaves it as the design grows. The sizes are where the growth that was there shows: state machines
/// made 457 allocations per entity at 200 modules before DS-925; use cases make 417 at 800, and every kind of
/// diagram 294 at 800, until DS-927 and DS-926.
class TestAllocationBudgetAtScale : public TestAllocationBudget {
 protected:
  /// The allocations of checking the design `files` make, written in a folder of its own, and its entities.
  std::pair<std::size_t, std::size_t> checkedDesign(const std::string& name, const std::map<std::string, std::string>& files) const {
    const auto dir = std::filesystem::temp_directory_path() / ("ds-budget-" + name + "-" + std::to_string(getpid()));
    std::filesystem::create_directories(dir);
    for (const auto& [file, text] : files) std::ofstream(dir / file) << text;
    const auto out = checked(dir.string());
    std::filesystem::remove_all(dir);
    return out;
  }
};

TEST_F(TestAllocationBudgetAtScale, TwoHundredModulesOfStateMachinesAllocateWithinTheBudgetPerEntity) {
  const auto [made, entities] = checkedDesign("machines", GeneratedDesign::stateMachines(200));
  EXPECT_GT(entities, 5'000u);
  EXPECT_LE(made, kPerEntity * entities + kStart) << made << " allocations for " << entities << " entities";
}

TEST_F(TestAllocationBudgetAtScale, EightHundredUseCasesAllocateWithinTheBudgetPerEntity) {
  const auto [made, entities] = checkedDesign("usecases", GeneratedDesign::useCases(800));
  EXPECT_GT(entities, 10'000u);
  EXPECT_LE(made, kPerEntity * entities + kStart) << made << " allocations for " << entities << " entities";
}

TEST_F(TestAllocationBudgetAtScale, EightHundredModulesWithEveryKindOfDiagramAllocateWithinTheBudgetPerEntity) {
  const auto [made, entities] = checkedDesign("diagrams", GeneratedDesign::everyDiagram(800));
  EXPECT_GT(entities, 28'000u);
  EXPECT_LE(made, kPerEntity * entities + kStart) << made << " allocations for " << entities << " entities";
}

// A rule over two ranges holds the pairs that break it, and no others (REQ-00757-1): 300 classes make 90,000 pairs.
// @verifies VER-00757-1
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
