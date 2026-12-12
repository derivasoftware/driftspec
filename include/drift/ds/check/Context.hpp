#ifndef DRIFTSPEC_CHECK_CONTEXT_HPP
#define DRIFTSPEC_CHECK_CONTEXT_HPP

#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "drift/ds/bind/Notes.hpp"
#include "drift/ds/check/Resolver.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

/// What every step of one check is given (DS-138): the model it checks, the metamodel it is written in, what the
/// binder collected, the resolver, the renames linking made and the identities already reported as undeclared.
class Context {
 public:
  /// Made once, for every run of one checker: it resolves names in `model`, the model written in `metamodel` (DS-425).
  Context(model::Model& model, const model::Metamodel& metamodel) : model_(model), metamodel_(metamodel), resolver_(model) {}
  /// A run starts over: what binding left to resolve and check, and nothing of the run before (DS-425).
  void reset(const bind::Notes& notes) {
    notes_ = &notes;
    renamed_.clear();
    reported_.clear();
    found_.clear();
  }

  model::Model& model() { return model_; }
  /// What a step that only checks is given: the model, to read.
  const model::Model& model() const { return model_; }
  /// The language the model is written in, handed to the checker (DS-351): the kinds by name, the relations, the fields.
  const model::Metamodel& metamodel() const { return metamodel_; }
  const Resolver& resolver() const { return resolver_; }
  /// What binding left to resolve and check: the references, the messages and the events (DS-354).
  const bind::Notes& notes() const {
    if (!notes_) throw std::logic_error("the context is read before a run reset it with the notes");
    return *notes_;
  }
  /// An identity after the renames linking made.
  std::string current(const std::string& id) const;
  std::map<std::string, std::string>& renamed() { return renamed_; }
  std::set<std::string>& reported() { return reported_; }
  const std::set<std::string>& reported() const { return reported_; }
  /// A finding of the step that is running; take() hands them back when it ends.
  void report(const drift::core::finding::Finding& finding) { found_.push_back(finding); }
  /// A finding that reads entities besides its subject (DS-1121): it binds those of `reads` the model declares, the
  /// subject and repeats left out, so a change to any of them explains a change to it (REQ-01482-1). A name that
  /// resolves to nothing, or to what is only expected, binds nothing.
  void report(drift::core::finding::Finding finding, const std::vector<std::string>& reads);
  /// `finding` binding the declared entities of `reads`, as report binds them: for a step that keeps its findings in a
  /// list of its own before it hands them over.
  drift::core::finding::Finding bound(drift::core::finding::Finding finding, const std::vector<std::string>& reads) const;
  /// `finding` keeping, of what it binds, the entities bound keeps of reads: for a finding made where no Context is (a
  /// machine, a rule's evaluation), which names what it reads in its bound (DS-1121).
  drift::core::finding::Finding declared(drift::core::finding::Finding finding) const;
  std::vector<drift::core::finding::Finding> take();
  /// A reach from `from` down to `target` that crosses something private (W-NOT-VISIBLE).
  void checkVisibility(const std::string& from, const std::string& target, const drift::core::finding::Location& location);
  /// A public member that shows a private type (W-PRIVATE-LEAK).
  void checkLeak(const std::string& from, const std::string& target, const drift::core::finding::Location& location);

 private:
  model::Model& model_;
  const model::Metamodel& metamodel_;
  Resolver resolver_;
  const bind::Notes* notes_ = nullptr;  ///< the run's, set by reset
  std::map<std::string, std::string> renamed_;
  std::set<std::string> reported_;
  std::vector<drift::core::finding::Finding> found_;
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_CONTEXT_HPP
