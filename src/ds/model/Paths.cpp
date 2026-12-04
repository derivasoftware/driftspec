#include "drift/ds/model/Paths.hpp"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/SequenceTree.hpp"

namespace drift {
namespace ds {
namespace model {

/// Which way a path goes at a frame, and the sides it may take (DS-582). Paths's own, as Branches is.
struct Choice {
  /// Take: the path takes one side, drawn inline. Skip: none. Keep: it cannot tell among some sides, the frame is
  /// drawn with them. Enter: a loop the path goes into, drawn as the loop it is.
  enum class Way { Take, Skip, Keep, Enter };
  Way way;
  std::set<int> sides;
};

/// The frames of one behaviour, read from its tree, and for each what its two sides name. Paths's own: declared
/// in no header, made by pathOf over the tree it walks.
class Branches {
 public:
  using Way = Choice::Way;

  explicit Branches(const SequenceTree& tree) : tree_(tree) {}
  /// The scenarios one side of a frame names, its own and those of the frames inside it.
  std::set<std::string> names(const Entity& f, int side) const;
  /// Which way the path named `scenario` goes at a frame.
  Choice decide(const Entity& f, const std::string& scenario) const;
  /// What one level of an alt chooses, its own side or one after it.
  Choice level(const Entity& f, int side, const std::string& scenario, const std::vector<std::set<std::string>>& named) const;

 private:
  const SequenceTree& tree_;
};

std::set<std::string> Branches::names(const Entity& f, int side) const {
  std::set<std::string> out;
  const std::string own = tree_.scenario(f.id, side);
  if (!own.empty()) out.insert(own);
  for (const auto& child : tree_.inside(f.id, side)) {
    const int sides = std::max<int>(1, static_cast<int>(tree_.sides(child).size()));
    for (int s = 0; s < sides; ++s)
      for (const auto& n : names(*tree_.model().find(child), s)) out.insert(n);
  }
  return out;
}

Choice Branches::decide(const Entity& f, const std::string& scenario) const {
  const int sides = std::max<int>(1, static_cast<int>(tree_.sides(f.id).size()));
  std::vector<std::set<std::string>> named;
  for (int side = 0; side < sides; ++side) named.push_back(names(f, side));
  const bool asked = !scenario.empty();
  // a loop is not a choice: every path goes through it, and one that names a branch inside goes into it
  if (Paths::fieldIn(f, "kind") == "loop") return {asked && named[0].count(scenario) ? Way::Enter : Way::Keep, {0}};
  // an attempt is not a choice either: its steps run on every path (DS-187)
  if (Paths::fieldIn(f, "kind") == "attempt") return {Way::Enter, {0}};
  // a handler runs only on a path that fails as it handles: one that names it; the default path does not fail
  if (Paths::fieldIn(f, "kind") == "handler") return asked && named[0].count(scenario) ? Choice{Way::Take, {0}} : Choice{Way::Skip, {}};
  return level(f, 0, scenario, named);
}

// A chain of else if is the nested form (DS-582): each level chooses between its own side and all the ones after it, as an
// alt whose else holds the next alt does.
Choice Branches::level(const Entity& f, int side, const std::string& scenario, const std::vector<std::set<std::string>>& named) const {
  const int sides = static_cast<int>(named.size());
  const bool last = side + 1 == sides;                             // an alt with no else, or any other frame
  const bool elseNext = side + 2 == sides && tree_.hasElse(f.id);  // an alt with a plain else
  const std::set<std::string>& then = named[static_cast<size_t>(side)];
  std::set<std::string> after;
  bool says = false;  // whether what comes after says anything: a message, or the scenario a plain else names
  for (int later = side + 1; later < sides; ++later) {
    after.insert(named[static_cast<size_t>(later)].begin(), named[static_cast<size_t>(later)].end());
    says = says || !tree_.firstOf(f.id, later).empty();
  }
  if (elseNext) says = says || !tree_.scenario(f.id, side + 1).empty();
  // the else of this level: its one side, or the next alt of the chain
  const auto otherwise = [&]() {
    return elseNext ? Choice{Way::Take, {side + 1}} : last ? Choice{Way::Skip, {}} : level(f, side + 1, scenario, named);
  };
  if (!scenario.empty() && then.count(scenario)) return {Way::Take, {side}};
  if (!scenario.empty() && after.count(scenario)) return otherwise();
  if (!says) return then.empty() ? Choice{Way::Keep, {side}} : Choice{Way::Skip, {}};  // a branch nobody asked for is not taken
  if (!then.empty() && after.empty()) return otherwise();
  if (then.empty() && !after.empty()) return {Way::Take, {side}};
  Choice both{Way::Keep, {side}};  // it cannot tell
  const Choice rest = otherwise();
  both.sides.insert(rest.sides.begin(), rest.sides.end());
  return both;
}

std::string Paths::fieldIn(const Entity& e, const std::string& key) {
  const auto f = e.fields.find(key);
  return f == e.fields.end() ? "" : f->second;
}

bool Paths::hasScenario(const std::string& sequence, const std::string& scenario) const {
  // a loop, an opt or a side of an alt that names it
  for (const auto& id : model_.index().members(sequence)) {
    const Entity* f = model_.find(id);
    if (f && f->kind == Kind::Frame && fieldIn(*f, "scenario") == scenario) return true;
  }
  return false;
}

std::vector<const Entity*> Paths::pathOf(const std::string& sequence, const std::string& scenario, std::set<std::string>* kept) const {
  const SequenceTree tree(model_, sequence);
  const Branches branches(tree);
  std::vector<const Entity*> out;
  for (const auto& id : tree.messages()) {
    const Entity* m = model_.find(id);
    bool taken = true;
    bool certain = true;  // every frame around it is a side the path takes, none it cannot tell
    std::vector<std::string> around;
    for (std::string frame = tree.frameOf(m->id); !frame.empty() && taken; frame = tree.frameOf(frame)) {
      const Entity& f = *model_.find(frame);
      const Choice choice = branches.decide(f, scenario);
      const Branches::Way way = choice.way;
      if (!choice.sides.count(tree.sideOf(f.id, m->id))) {
        taken = false;  // skipped, or on a side the path does not take
      } else if (way == Branches::Way::Keep) {
        certain = false;
        around.push_back(f.id);
      } else if (way == Branches::Way::Enter) {
        around.push_back(f.id);
      }
    }
    if (!taken) continue;
    if (kept) kept->insert(around.begin(), around.end());
    out.push_back(m);
    if (certain && fieldIn(*m, "return") == "true") break;  // the path ends here
  }
  return out;
}

std::string Paths::holderOf(const std::string& sequence) const {
  const Entity* subject = model_.find(Identity(sequence).subject().text());
  if (!subject) return "";
  const bool member = subject->kind == Kind::Method || subject->kind == Kind::Function || subject->kind == Kind::Operation;
  return member ? subject->scope : subject->id;
}

}  // namespace model
}  // namespace ds
}  // namespace drift
