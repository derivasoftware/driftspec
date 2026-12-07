#ifndef DRIFTSPEC_QUERY_FILTER_HPP
#define DRIFTSPEC_QUERY_FILTER_HPP

#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace query {

/// What to take from the model (DS-127): a filter carries its own criteria, given when it is
/// built, and reads the model it is handed; it gives back identities and never draws. The query
/// applies any filter it is given; a filter of our own is a class with select(), built and passed.
class IFilter {
 public:
  virtual ~IFilter() = default;
  virtual std::set<std::string> select(const model::Model& model) const = 0;
  /// What the diagram's patterns take, without what is drawn around it (DS-423): for a class diagram its boxes, for
  /// any other diagram what it selects.
  virtual std::set<std::string> boxes(const model::Model& model) const = 0;
};

/// A class diagram: its include patterns minus its exclude patterns, grown by its neighbours,
/// and the modules and packages around what it holds; when the diagram it is built for writes a
/// cut (`open:`, `close:`, `cut:`), what a closed box holds is not shown, the box stands for it.
class ClassFilter : public IFilter {
 public:
  /// `cutOf` is the identity of the diagram whose cut it applies; empty for none. The cut is read in `metamodel`,
  /// the language of the models it is handed (DS-351).
  ClassFilter(const model::Metamodel& metamodel, std::vector<std::string> include, std::vector<std::string> exclude, int neighbours,
              std::string cutOf = "");
  std::set<std::string> select(const model::Model& model) const override;
  /// What the patterns and the neighbours take, without the boxes around it.
  std::set<std::string> boxes(const model::Model& model) const override;

 private:
  const model::Metamodel& metamodel_;
  std::vector<std::string> include_;
  std::vector<std::string> exclude_;
  int neighbours_ = 0;
  std::string cutOf_;
};

/// A behaviour a sequence diagram takes, and the scenario it follows ("*" for every branch).
struct Behaviour {
  const model::Entity* sequence = nullptr;
  std::string path;
};

/// A sequence diagram: the behaviours its patterns name (a subject, a scenario, a prefix), and
/// who takes part in them, walked into what they call as far as the diagram says; on a cut, each
/// one is the box that stands for it.
class SequenceFilter : public IFilter {
 public:
  /// How deep a diagram follows the calls: `depth: n`, `*` for every level (the guard against recursion is what ends
  /// it), none when it is not written or is no number (a finding). A sequence and a tour read it alike (DS-369).
  static int levelsOf(const model::Entity& diagram);
  /// `cutOf` is the identity of the diagram whose cut it applies; empty for none. The cut is read in `metamodel`,
  /// the language of the models it is handed (DS-351).
  SequenceFilter(const model::Metamodel& metamodel, std::vector<std::string> include, int depth, std::string cutOf = "");
  std::set<std::string> select(const model::Model& model) const override;
  /// What it selects: nothing is drawn around it (DS-423).
  std::set<std::string> boxes(const model::Model& model) const override { return select(model); }
  /// The behaviours taken, in the order the patterns name them.
  std::vector<Behaviour> behaviours(const model::Model& model) const;

 private:
  /// What every identity a pattern names starts with (DS-939): the subject before ` / scenario`, what comes before a
  /// final *, else the pattern itself.
  static std::string startOf(const std::string& pattern);

  const model::Metamodel& metamodel_;
  std::vector<std::string> include_;
  int depth_ = 0;
  std::string cutOf_;
};

/// A calls diagram (DS-674): the functions its patterns take, and what they call, each on its box (a function its own,
/// a method or an operation its holder's).
class CallsFilter : public IFilter {
 public:
  explicit CallsFilter(std::vector<std::string> include);
  /// What it draws as boxes, and the modules and packages around them.
  std::set<std::string> select(const model::Model& model) const override;
  /// The functions the patterns take, and the boxes of what they call.
  std::set<std::string> boxes(const model::Model& model) const override;
  /// The functions the patterns take: the callers it draws the calls of.
  std::set<std::string> callers(const model::Model& model) const;

 private:
  std::vector<std::string> include_;
};

/// A call tree (DS-675): the functions and methods its patterns take, and what their calls reach, `levels` deep.
class CallTreeFilter : public IFilter {
 public:
  CallTreeFilter(std::vector<std::string> include, int levels);
  /// What the trees reach: every function, method or operation a call of them names.
  std::set<std::string> select(const model::Model& model) const override;
  /// What it selects: nothing is drawn around it.
  std::set<std::string> boxes(const model::Model& model) const override { return select(model); }
  /// The roots: the functions and methods the patterns take, by identity.
  std::vector<std::string> roots(const model::Model& model) const;
  /// How many levels of calls below a root (`depth: n`, `*` for every level; one when not written).
  int levels() const { return levels_; }

 private:
  std::vector<std::string> include_;
  int levels_ = 1;
};

/// A callers diagram (DS-677): the functions, methods or operations its patterns take, and every function that reaches
/// them through calls, up to the entry points.
class CallersFilter : public IFilter {
 public:
  explicit CallersFilter(std::vector<std::string> include);
  /// What reaches the targets, and the targets.
  std::set<std::string> select(const model::Model& model) const override;
  /// What it selects: nothing is drawn around it.
  std::set<std::string> boxes(const model::Model& model) const override { return select(model); }
  /// The targets: what the patterns take, by identity.
  std::vector<std::string> targets(const model::Model& model) const;

 private:
  std::vector<std::string> include_;
};

/// A state diagram: the machines it names and the states of each that the design describes.
class StateFilter : public IFilter {
 public:
  explicit StateFilter(std::vector<std::string> include);
  std::set<std::string> select(const model::Model& model) const override;
  /// What it selects: nothing is drawn around it (DS-423).
  std::set<std::string> boxes(const model::Model& model) const override { return select(model); }
  /// The machines taken, in the order the patterns name them.
  std::vector<std::string> machines(const model::Model& model) const;

 private:
  std::vector<std::string> include_;
};

/// A requirements diagram: the artefacts its patterns name and their umbrella: what refines them,
/// and, as shown, what verifies and what realises them; on a cut, what realises is the box that
/// stands for it.
class RequirementsFilter : public IFilter {
 public:
  /// `cutOf` is the identity of the diagram whose cut it applies; empty for none. The cut is read in `metamodel`,
  /// the language of the models it is handed (DS-351).
  RequirementsFilter(const model::Metamodel& metamodel, std::vector<std::string> include, bool design, bool verifications,
                     std::string cutOf = "");
  std::set<std::string> select(const model::Model& model) const override;
  /// What it selects: nothing is drawn around it (DS-423).
  std::set<std::string> boxes(const model::Model& model) const override { return select(model); }

 private:
  const model::Metamodel& metamodel_;
  std::vector<std::string> include_;
  bool design_ = true;
  bool verifications_ = true;
  std::string cutOf_;
};

/// The one place that names the filter of each kind of diagram (DS-385), as StepFactory names the steps of the check
/// (DS-382): what asks what a diagram takes asks it here, and never names a filter itself.
class FilterFactory {
 public:
  /// The filter of `diagram`'s kind, built from its fields and read in `metamodel` (DS-351); null when the entity is
  /// no diagram.
  static std::unique_ptr<IFilter> of(const model::Metamodel& metamodel, const model::Entity& diagram);

 private:
  /// A number field of a diagram: `every` when it is written `*`, 0 when it is not written or is no number an int holds.
  static int number(const model::Entity& diagram, const std::string& key, int every);
};

}  // namespace query
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_QUERY_FILTER_HPP
