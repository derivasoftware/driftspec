#ifndef DRIFTSPEC_QUERY_LOOSENAMES_HPP
#define DRIFTSPEC_QUERY_LOOSENAMES_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/ds/model/Model.hpp"
#include "drift/ds/query/Query.hpp"

namespace drift {
namespace ds {
namespace query {

/// The names of a design that link nothing and look like one it declares (DS-831): a type's, a parameter's, a
/// return's, or the receiver of a message. A name that looks like none is the code's, and is not told.
class LooseNames {
 public:
  explicit LooseNames(const model::Model& model);
  std::vector<Answer> all() const;

 private:
  /// The types an attribute, a parameter or a return is written with, one after another.
  static std::string typesOf(const model::Entity& e);
  /// The names written in a type: std::map<std::string, Stokc> has std::map, std::string and Stokc.
  static std::vector<std::string> namesIn(const std::string& type);
  /// A slip of the hand keeps the first letter capital or not: bool is no Tool.
  static bool capital(const std::string& name);
  static std::string lastOf(const std::string& name);
  /// Whether the names before the last one of `written` are all in the identity.
  static bool qualifies(const std::string& written, const std::string& id);
  void ofType(const model::Entity& holder, const std::string& type, std::vector<Answer>& out) const;
  /// The names a sequence makes: its locals, and the results of its calls.
  std::set<std::string> boundIn(const std::string& sequence) const;
  void ofReceiver(const model::Entity& message, std::vector<Answer>& out) const;
  const model::Model& model_;
  std::map<std::string, std::vector<std::string>> declared_;  ///< the identities of the types declared, by their last name
  std::map<std::string, int> written_;                        ///< how often each name is written in a type
};

}  // namespace query
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_QUERY_LOOSENAMES_HPP
