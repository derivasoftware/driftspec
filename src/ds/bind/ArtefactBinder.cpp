#include "drift/ds/bind/ArtefactBinder.hpp"

#include "drift/core/text/Text.hpp"
#include "drift/ds/parse/Field.hpp"

namespace drift {
namespace ds {
namespace bind {

using drift::core::parse::TreeReader;
using parse::Field;

std::vector<std::string> ArtefactBinder::kinds() const { return {"requirement", "verification", "constraint"}; }

void ArtefactBinder::bind(TSNode node, const BindContext& ctx) const {
  const std::string& scope = ctx.scope;
  const std::string& owner = ctx.owner;
  const drift::core::finding::Location loc = ctx.locationOf(node);
  if (ExtensionBinder::extends(node, ctx.reader.child(node, Field::id))) {
    const model::Kind kind = TreeReader::is(node, "requirement")    ? model::Kind::Requirement
                             : TreeReader::is(node, "verification") ? model::Kind::Verification
                                                                    : model::Kind::Constraint;
    const std::string written = ctx.reader.fieldText(node, Field::id);
    extensions_.bind(node, ctx, ctx.artefact(written, loc), kind, written, scope, loc);
    return;
  }
  model::Entity e;
  e.kind = TreeReader::is(node, "requirement")    ? model::Kind::Requirement
           : TreeReader::is(node, "verification") ? model::Kind::Verification
                                                  : model::Kind::Constraint;
  e.name = ctx.reader.fieldText(node, Field::id);
  e.id = ctx.artefact(e.name, loc);  // process artefacts are identified by id (R5), in their spec (REQ-00907-1)
  e.scope = scope;
  e.location = loc;
  fields_.bind(node, ctx, e);
  const std::string title = ctx.reader.fieldText(node, Field::title);
  if (!title.empty()) e.fields["title"] = std::string(drift::core::text::trimWhitespace(title));  // the one-line form
  const model::Kind kind = e.kind;
  const model::Entity& declared = ctx.declare(std::move(e));  // the model takes it, not a copy (DS-1286)
  if (!owner.empty()) {
    // nesting gives the relation (R3): a verification verifies the requirement it is in,
    // a requirement refines the requirement it is in, anything else is about its owner
    const model::Entity* ownerEntity = ctx.find(owner);
    const bool inRequirement = ownerEntity && ownerEntity->kind == model::Kind::Requirement;
    // nesting an artefact in a class, a member or a function says what annotating it says: the entity answers
    // to the requirement or obeys the constraint (Owner, 2026-11-15; DS-217). In a box it gives its level
    const bool inDesign = ownerEntity && ownerEntity->kind != model::Kind::Package && ownerEntity->kind != model::Kind::Module &&
                          ownerEntity->kind != model::Kind::Requirement;
    if (inDesign && kind == model::Kind::Requirement) {
      ctx.relate({"satisfies", owner, declared.id, loc, ""});
    } else if (inDesign && kind == model::Kind::Constraint) {
      ctx.relate({"constrained-by", owner, declared.id, loc, ""});
    } else {
      std::string relation = "about";
      if (inRequirement && kind == model::Kind::Verification) relation = "verifies";
      if (inRequirement && kind == model::Kind::Requirement) relation = "refines";
      ctx.relate({relation, declared.id, owner, loc, ""});
    }
  }
  // a parent: field is kept as written: one representation per concept, nesting or @refines, and the field is
  // W-PARENT-IGNORED, generated from the driftspec domain (ArtefactChecks, DS-596)
  annotations_.bind(node, ctx, declared.id, scope);
  ctx.within(scope, declared.id).children(node);  // nested verifications and constraints
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
