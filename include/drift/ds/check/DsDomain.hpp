#ifndef DRIFTSPEC_CHECK_DSDOMAIN_HPP
#define DRIFTSPEC_CHECK_DSDOMAIN_HPP

#include <map>
#include <string>
#include <vector>

#include "drift/core/rules/IDomain.hpp"
#include "drift/ds/check/Facts.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace drift {
namespace ds {
namespace check {

/// DriftSpec's language as the core's rule engine asks of it (DS-1201 T4-0): its kinds, relations and fields from the
/// metamodel, by the names a rule writes, and what lies unread from the facts. Written by hand until DS-1203 generates
/// it from DriftSpec's .dd. Each answer is the one ds's rule validator and evaluator gave reading the metamodel.
/// One thread uses a DsDomain: values() fills its cache as fields are asked (a family's member, local.x, cannot be
/// known before), so a check that validated rules in parallel would give each thread its own.
class DsDomain : public drift::core::rules::IDomain {
 public:
  DsDomain(const model::Metamodel& metamodel, const Facts& facts);

  bool isKind(const std::string& name) const override;
  /// An artefact's kind: requirement, verification, constraint, use case (DS-799).
  bool isConstantKind(const std::string& kind) const override;
  /// A package's (DS-799).
  bool isNamespaceKind(const std::string& kind) const override;
  bool isRelation(const std::string& name) const override;
  /// As the metamodel's relation joins it: by its pairs when it has them, else by its ends (any kind when empty).
  bool joins(const std::string& relation, const std::string& kind, bool from) const override;
  /// Every field a kind declares by one name; a family (local.*) is no one name.
  const std::vector<std::string>& fields() const override { return fields_; }
  bool declares(const std::string& field) const override;
  bool isList(const std::string& field) const override;
  /// An artefact's identity, as ds writes it: REQ-00001-1 (DS-799).
  bool identityShaped(const std::string& written) const override { return Facts::idShaped(written); }
  /// The values every kind that declares the field closes it to, together; nullptr when one leaves it open, declares it
  /// a list of names, or none declares it.
  const std::vector<std::string>* values(const std::string& field) const override;
  const std::string& severityField() const override { return severityField_; }
  const std::string& warningValue() const override { return warningValue_; }
  bool intoUnread(const std::string& name) const override { return facts_.intoUnread(name); }

 private:
  const model::Metamodel& metamodel_;
  const Facts& facts_;
  std::vector<std::string> fields_;
  mutable std::map<std::string, std::vector<std::string>> closed_;  ///< values(field), worked out once per field asked
  std::string severityField_{"severity"};
  std::string warningValue_{"warning"};
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_CHECK_DSDOMAIN_HPP
