#ifndef DRIFTSPEC_EXPORT_JSONEXPORT_HPP
#define DRIFTSPEC_EXPORT_JSONEXPORT_HPP

#include <string>
#include <utility>
#include <vector>

#include "drift/core/emit/Sink.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/model/Walkthrough.hpp"

namespace drift {
namespace ds {
namespace exporter {

/// Serialises the resolved model (entities, relations, findings) as JSON, into the sink it is lent (DS-397). An
/// entity and a list of relations are written the same way alone as inside the whole model: one shape for every
/// reader. Each record writes its fields in byte order.
class JsonExport {
 public:
  /// Writes in the language of `metamodel`: the kinds by their names, and the metamodel itself (DS-341).
  explicit JsonExport(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  /// The whole model as one document, indented or compact as the sink writes.
  void render(const model::Model& model, drift::core::emit::ISink& out_sink) const;
  /// One entity, as the export writes it; a rule's or a definition's with its clauses, read from `model` (DS-1019).
  void entity(const model::Entity& entity, const model::Model& model, drift::core::emit::ISink& out_sink) const;
  /// Relations, as the export writes them, in the order given.
  void relations(const std::vector<model::Relation>& relations, drift::core::emit::ISink& out_sink) const;
  /// Where each field of an entity is written: its key, the whole of it and its value, in the order written
  /// (REQ-01772-2). No entity of the export carries them: only who writes a file asks.
  void places(const std::vector<model::FieldPlace>& written, drift::core::emit::ISink& out_sink) const;

  /// Findings or coverage: code, location, message and severity; as the export writes them, so another document lists
  /// findings in the one shape (ds delta changes, DS-1099).
  void findings(const std::vector<drift::core::finding::Finding>& findings, drift::core::emit::ISink& out_sink) const;

 private:
  /// Where a model element is written, and where it ends when known: the place right after its last character (DS-172).
  static void location(const drift::core::finding::Location& l, drift::core::emit::ISink& out_sink);
  /// One relation: its kind, ends, location and multiplicity when set.
  static void relation(const model::Relation& r, drift::core::emit::ISink& out_sink);
  /// A callable's or a template's parameters as records, param_records beside the params text: name, type and default,
  /// each field in byte order, what is not written left out (DS-1053).
  static void paramRecords(const std::vector<model::Param>& params, drift::core::emit::ISink& out_sink);
  /// A machine's transitions and rules as records, each field in byte order, what is not written left out (DS-384).
  static void machineTransitions(const std::vector<model::WrittenTransition>& transitions, drift::core::emit::ISink& out_sink);
  static void machineRules(const std::vector<model::WrittenRule>& rules, drift::core::emit::ISink& out_sink);
  /// A rule's or a definition's clauses, one record per line written, in the order its fields join them (DS-1019):
  /// its key (for, where, holds, never, if), the line's place and the place of each part, a range of for or a literal
  /// of the others: where ds places a finding about it, so another reader of the rule places its own there too.
  static void clauses(const drift::core::rules::Formula& formula, drift::core::emit::ISink& out_sink);
  /// What breaks each rule, structured (DS-108): its bindings, its witness and where.
  static void breaches(const model::Model& model, drift::core::emit::ISink& out_sink);
  /// The names of kinds, in the order given.
  void kindNames(const std::vector<model::Kind>& kinds, drift::core::emit::ISink& out_sink) const;
  /// The language the model is written in: every kind with its fields, flags and parents, every relation with its ends.
  void metamodel(drift::core::emit::ISink& out_sink) const;
  /// Text pairs, each a list of two: the bindings and the witness of a breach.
  static void pairs(const std::vector<std::pair<std::string, std::string>>& pairs, drift::core::emit::ISink& out_sink);
  /// Texts, as a list.
  static void texts(const std::vector<std::string>& texts, drift::core::emit::ISink& out_sink);
  /// Every walkthrough, by identity, its steps in order (DS-471).
  static void walkthroughs(const std::vector<model::Walkthrough>& walks, drift::core::emit::ISink& out_sink);

  const model::Metamodel& metamodel_;
};

}  // namespace exporter
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_EXPORT_JSONEXPORT_HPP
