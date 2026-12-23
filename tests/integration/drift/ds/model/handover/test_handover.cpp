// @verifies VER-00440-1
#include <gtest/gtest.h>

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <new>
#include <string>
#include <utility>

#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

// Every allocation of this test's process is counted (its own executable, a directory of its own): what the model
// keeps when it is handed an entity or a relation, against what it keeps when given a copy (REQ-00380-1).
namespace {
std::atomic<std::size_t> allocations{0};
}  // namespace

void* operator new(std::size_t size) {
  allocations.fetch_add(1, std::memory_order_relaxed);
  if (void* p = std::malloc(size ? size : 1)) return p;
  throw std::bad_alloc();
}
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
  allocations.fetch_add(1, std::memory_order_relaxed);
  return std::malloc(size ? size : 1);
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }

namespace {

using drift::ds::model::Entity;
using drift::ds::model::Kind;
using drift::ds::model::Model;
using drift::ds::model::Relation;

constexpr int kMany = 1000;
const std::string kFile = "a/long/path/to/the/design/file.ds";  // longer than a short string: copying it allocates
// longer than a short string in every library, so copying it allocates: libc++ (macOS) keeps up to 22 characters in
// place, and a name of 22 copied without allocating there (DS-915)
const std::string kName = "AClassWithAVeryLongNameIndeed";

std::string idOf(int i) { return "shop@cart::AClassWithALongName" + std::to_string(i); }

/// The model keeps what it is handed (DS-726): an entity or a relation the caller gives up is kept as it is, uncopied.
class TestHandover : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  /// The allocations of relating kMany relations, each handed over or each given as a copy.
  std::size_t relating(bool handed) const {
    Model model{metamodel};
    std::vector<Relation> made;
    for (int i = 0; i < kMany; ++i) made.push_back({"uses", idOf(i), idOf(i + 1), {kFile, i + 1, 1}, ""});
    const std::size_t before = allocations.load();
    for (auto& r : made) {
      if (handed)
        model.relate(std::move(r));
      else
        model.relate(r);
    }
    return allocations.load() - before;
  }

  /// The allocations of declaring kMany entities, each handed over or each given as a copy.
  std::size_t declaring(bool handed) const {
    Model model{metamodel};
    std::vector<Entity> made;
    for (int i = 0; i < kMany; ++i) {
      Entity e;
      e.kind = Kind::Class;
      e.id = idOf(i);
      e.name = kName + std::to_string(i);
      e.scope = "shop@cart";
      e.location = {kFile, i + 1, 1};
      made.push_back(std::move(e));
    }
    const std::size_t before = allocations.load();
    for (auto& e : made) {
      if (handed)
        model.declare(std::move(e));
      else
        model.declare(e);
    }
    return allocations.load() - before;
  }
};

TEST_F(TestHandover, ARelationHandedOverIsKeptUncopied) {
  // a copy allocates its two long identities and its file at least: handed over, none of the three
  EXPECT_LE(relating(true) + 3 * kMany, relating(false));
}

TEST_F(TestHandover, AnEntityHandedOverIsKeptUncopied) {
  // a copy allocates its identity, its name and its file at least: handed over, none of the three
  EXPECT_LE(declaring(true) + 3 * kMany, declaring(false));
}

}  // namespace
