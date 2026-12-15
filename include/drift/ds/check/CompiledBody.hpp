#ifndef DRIFTSPEC_CHECK_COMPILEDBODY_HPP
#define DRIFTSPEC_CHECK_COMPILEDBODY_HPP

#include <regex>
#include <string>
#include <vector>

#include "drift/core/rules/Extension.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

/// A body of a formula as the solver reads it (DS-507): each term's slot, as Variables compiled it, and what its
/// constants stand for, resolved in the facts the first time the body is solved. The facts record every constant before
/// any solve, so a name is looked up in the facts once per body, never at every step.
struct CompiledBody {
  std::string owner;                            ///< the formula it was compiled for: its constants are that owner's (DS-1116)
  std::vector<drift::ds::model::Literal> body;  ///< the body it was compiled from: no other body is answered with it (DS-1116)
  std::vector<std::vector<int>> slots;          ///< per literal and term: its slot, as Variables compiled it
  /// per literal and term: what a constant stands for ("" when it names nothing), or the value's text among the solver's
  /// own (DS-885); null for a variable
  std::vector<std::vector<const std::string*>> constants;
  std::vector<const std::string*> calls;  ///< per literal: the definition a call applies; null for none
  /// per literal: what the call's definition holds, once the facts hold any; looked up until then, and never again after
  /// (DS-885). A pointer into the Facts the Solver reads: it holds while those Facts live, and the Solver, which keeps
  /// its compiled bodies, keeps those Facts by reference, so it never outlives them. The Facts keep each extension in a
  /// std::map node, which an insert never moves, and they never erase one.
  mutable std::vector<const drift::core::rules::Extension*> extensions;
  std::vector<int> relations;               ///< per literal: the index of the relation it reads; -1 for none (DS-765)
  std::vector<int> kinds;                   ///< per literal: the index of the kind it reads; -1 for none (DS-765)
  std::vector<const std::regex*> patterns;  ///< per literal: the pattern a match compiled to; null for none (DS-706)
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_COMPILEDBODY_HPP
