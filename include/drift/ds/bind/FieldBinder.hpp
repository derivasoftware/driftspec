#ifndef DRIFTSPEC_BIND_FIELDBINDER_HPP
#define DRIFTSPEC_BIND_FIELDBINDER_HPP

#include <string>
#include <vector>

#include "drift/ds/bind/BindContext.hpp"

namespace drift {
namespace ds {
namespace bind {

/// The `key: value` fields every construct may write (DS-356): read into the entity. A repeated key accumulates when its
/// field takes a list (names, patterns, records) or its kind does not declare it; one that takes one value keeps the
/// first and reports the second as W-FIELD-REPEATED (DS-616).
class FieldBinder {
 public:
  /// The fields written in `node`, into `out_entity`.
  void bind(TSNode node, const BindContext& ctx, model::Entity& out_entity) const;

 private:
  /// Where a field is written, and its value within it.
  static model::FieldPlace placeOf(TSNode field, const std::string& key, const BindContext& ctx);
  static bool takesOne(model::FieldType type);
  /// `patterns` with each artefact named as the specs read name it (REQ-00907-1); as written when none changes.
  static std::string artefactsNamed(const std::string& patterns, const BindContext& ctx, const drift::core::finding::Location& at);
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_FIELDBINDER_HPP
