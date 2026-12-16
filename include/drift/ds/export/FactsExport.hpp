#ifndef DRIFTSPEC_EXPORT_FACTSEXPORT_HPP
#define DRIFTSPEC_EXPORT_FACTSEXPORT_HPP

#include <string>
#include <vector>

#include "drift/core/facts/FactBase.hpp"
#include "drift/core/facts/FieldClass.hpp"
#include "drift/core/facts/Perspective.hpp"
#include "drift/core/finding/Location.hpp"
#include "drift/core/rules/FactWords.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace exporter {

/// The checked model as facts (DS-1035, REQ-01307-1): what the JSON export writes, in the shape every drift tool fills
/// and driftcore's delta reads. Each kind is declared with the perspective its category gives and whether its children
/// are kept in the order written; each relation with whether the checker makes it; each field of a kind with the class
/// its metamodel source and type give. The entity's own name, flags, expectedness and place are fields too, marked
/// with an @ so no field a kind declares can take their name.
class FactsExport {
 public:
  explicit FactsExport(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  /// Writes `model` into `out_facts`, read in `roots`, and seals it: every entity by its id inside its scope, the
  /// children of an ordered kind in the order written; every relation the index holds; every finding and every open
  /// item of coverage, each binding its subject.
  void fill(const model::Model& model, const std::vector<std::string>& roots, drift::core::facts::FactBase& out_facts) const;
  /// The same, the frame naming `engine` as the engine that checked it instead of this metamodel's version (DS-1040):
  /// for a caller holding a model another engine checked, as a test of the findings delta's engine cause does.
  void fill(const model::Model& model, const std::vector<std::string>& roots, drift::core::facts::FactBase& out_facts,
            const std::string& engine) const;

  /// The relation kind a capture is written under (@contains, DS-950): a contains the model's tree leaves out, so the
  /// facts do not call it contains (DS-1205).
  static constexpr const char* kCaptures = "captures";
  /// The words of these facts by role, as driftcore's rules read them (DS-1201 T3): what holds what, a capture, a
  /// call, the @ fields, the prefixes of a position, and the marks a scope ends with (a package's @, a namespace's ::).
  static drift::core::rules::FactWords words();

 private:
  void declare(drift::core::facts::FactBase& out_facts) const;  ///< every kind, relation and field the metamodel names
  drift::core::facts::FieldClass classOf(model::Kind kind, const std::string& key) const;
  static drift::core::facts::Perspective perspective(model::Category category);
  /// `file` as said inside the first of `roots` that holds it, '/' between its parts; under none, as it was read
  /// (DS-1155: one version read under two paths writes the same places).
  static std::string relative(const std::string& file, const std::vector<std::string>& roots);
  /// `file`:line:column, `file` being the location's file as said; "" when nowhere.
  static std::string place(const drift::core::finding::Location& location, const std::string& file);
  /// The same into `out_text`, its buffer reused; false, and empty, when nowhere (DS-1056).
  static bool place(const drift::core::finding::Location& location, const std::string& file, std::string& out_text);

  const model::Metamodel& metamodel_;
};

}  // namespace exporter
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_EXPORT_FACTSEXPORT_HPP
