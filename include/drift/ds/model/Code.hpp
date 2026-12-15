#ifndef DRIFTSPEC_MODEL_CODE_HPP
#define DRIFTSPEC_MODEL_CODE_HPP

#include <cstddef>

namespace drift {
namespace ds {
namespace model {

/// A finding code of the catalogue (DS-379), in the catalogue's order: a finding is made from one through the
/// metamodel, so a code the catalogue does not hold does not compile. Each value is the printed code with - as _.
enum class Code : std::size_t {
  E_SYNTAX,
  E_ENCODING,
  E_NAME_RESERVED,
  E_DUPLICATE_IDENTITY,
  E_MSG_ARITY,
  E_MODIFIER_CONFLICT,
  E_ANNOTATION_IN_TYPE,
  E_OPERATOR_UNDECLARED,
  E_OWNERSHIP_CYCLE,
  E_RELATION_KIND,
  E_REF_UNPINNED,
  E_REFINES_CYCLE,
  E_INHERITANCE_CYCLE,
  E_TEMPLATE_BOUND,
  E_DATACLASS_ABSTRACT,
  W_REF_UNDECLARED,
  W_NAME_AMBIGUOUS,
  W_REVISION_DRIFT,
  W_PARENT_IGNORED,
  W_FIELD_UNKNOWN,
  W_ANNOTATION_UNKNOWN,
  W_DIAGRAM_UNDECLARED,
  W_RULE_NEVER_MATCHES,
  W_REFINES_UPWARD,
  W_SATISFIES_OUTSIDE_HOME,
  W_INTERFACE_SIGNATURE,
  W_HANDLER_UNREACHED,
  W_FIELD_VALUE,
  W_FIELD_REPEATED,
  W_MSG_UNDECLARED,
  W_MSG_NOT_STATIC,
  W_MSG_UNRESOLVED,
  W_ARG_TYPE,
  W_RETURN_TYPE,
  W_SCENARIO_UNDECLARED,
  W_SCENARIO_TWICE,
  W_LEVEL_NO_CROSSING,
  W_LEVEL_ORDER,
  W_LEVEL_NOT_BELOW,
  W_STATE_OVERLAP,
  W_STATE_VALUE,
  W_STATE_UNDECLARED,
  W_STATE_IMPOSSIBLE,
  W_STATE_ORDER,
  W_MESSAGE_NO_OPERATION,
  W_OPERATION_NO_BEHAVIOUR,
  W_OUTCOME_MISMATCH,
  W_EVENT_UNDECLARED,
  W_ACTION_UNDECLARED,
  W_VIEW_UNDECLARED,
  W_VIEW_UNREACHABLE,
  W_STATE_UNREACHABLE,
  W_STATE_LEAVES_FINAL,
  W_FAILURE_UNDECLARED,
  W_FAILURE_UNREACHED,
  W_VIEW_NO_WAY_OUT,
  W_NOT_VISIBLE,
  W_PRIVATE_LEAK,
  W_DIAGRAM_DEPTH,
  W_DIAGRAM_NEIGHBOURS,
  W_REQ_NO_VERIFICATION,
  W_VER_NO_TEST,
  W_RULE_NO_REQUIREMENT,
  W_RULE_NO_CLAIM,
  W_DEFINITION_NO_CASE,
  E_RULE_BROKEN,
  W_RULE_BROKEN,
  E_RULE_UNKNOWN,
  E_RULE_ARITY,
  E_RULE_UNSAFE,
  E_RULE_UNSTRATIFIED,
  W_CONSUMES_UNDECLARED,
  W_CONSUMES_UNUSED,
  W_CONSUMES_BYPASS,
  W_LANGUAGE_UNKNOWN,
  W_USECASE_UNDECLARED,
  W_USECASE_SIGNATURE,
  W_USECASE_OUTCOME_UNHANDLED,
  W_SCENARIO_NO_OUTCOME,
  W_USECASE_UNREALISED,
  E_RULE_PATTERN,
  E_RULE_RESERVED,
  W_REQ_UNREALISED,           ///< an approved requirement that nothing satisfies (DS-429)
  W_CST_NO_VERIFICATION,      ///< an approved constraint that nothing verifies (DS-430)
  W_WALK_UNDECLARED,          ///< a walkthrough's step names a diagram or an entity nothing declares (DS-469)
  W_WALK_NOT_SHOWN,           ///< a step lights what the diagram it shows does not draw (DS-469)
  W_WALK_AT,                  ///< a step's callout points at what the step does not light (DS-469)
  W_WALK_EMPTY,               ///< a walkthrough with no step, or a step that shows nothing or says nothing (DS-469)
  W_OUTCOME_FAILURE_UNKNOWN,  ///< an outcome is the end of a failure named nowhere (DS-467)
  W_OUTCOME_FAILURE_TWICE,    ///< two outcomes of one use case are the end of the same failure (DS-467)
  E_STORY_NO_SENDER,          ///< a message of a requirement's story names no sender: a story has no self (DDEV-1700)
  E_REF_UNKNOWN,              ///< a ref names a story nobody tells, or stands over a name its sequence does not know (DDEV-1701)
  E_STORY_NO_RECEIVER,        ///< a message of a requirement's story names no box it reaches: a story has no self to call (DDEV-1707)
  E_CAPTURE_UNKNOWN,          ///< a deployment's @contains names nothing declared, or a pattern no box matches (DS-950)
  E_CONTAINS_CYCLE,           ///< deployments hold each other through @contains, at any depth (DS-950)
  W_CAPTURE_REPEATED,         ///< a deployment holds one box twice: captured again, or captured and nested (DS-950)
  W_REVISION_STALE,           ///< an approved artefact whose claim changed between two versions under one revision (DS-1099)
  last_ = W_REVISION_STALE    ///< the last code, as driftcore's catalogue checks one row per code (DS-604)
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_CODE_HPP
