#include "drift/ds/model/ModuleVariables.hpp"

#include <algorithm>
#include <iterator>
#include <tuple>

#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace model {

std::vector<const Entity*> ModuleVariables::of(const std::vector<const Entity*>& members) {
  std::vector<const Entity*> out;
  std::copy_if(members.begin(), members.end(), std::back_inserter(out),
               [](const Entity* m) { return m != nullptr && m->kind == Kind::Attribute; });
  std::stable_sort(out.begin(), out.end(), [](const Entity* a, const Entity* b) {
    return std::tie(a->location.file, a->location.line) < std::tie(b->location.file, b->location.line);
  });
  return out;
}

}  // namespace model
}  // namespace ds
}  // namespace drift
