#ifndef DRIFTSPEC_MACHINE_SENDERS_HPP
#define DRIFTSPEC_MACHINE_SENDERS_HPP

#include <map>
#include <string>
#include <vector>

#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace machine {

/// The behaviours written that send a message to each subject, read once for every machine a check holds
/// (DS-925). A behaviour that sends nothing to a machine's subject makes no call of its events, so only these are
/// walked: before, each machine walked every behaviour of the model, twice.
class Senders {
 public:
  explicit Senders(const model::Model& model);
  /// The model's one, made at the first question and kept by the model until it changes (DS-938): every state
  /// diagram drawn reads the same, and none reads every behaviour of the model.
  static const Senders& over(const model::Model& model);
  /// The behaviours that send a message to `subject`, in the order the model holds them; none when none does.
  /// Its receiver is the type the message is sent to, or the holder of the behaviour for a message to self, as a
  /// call of an event is told (Calls).
  const std::vector<const model::Entity*>& of(const std::string& subject) const;

 private:
  std::map<std::string, std::vector<const model::Entity*>> bySubject_;
};

}  // namespace machine
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MACHINE_SENDERS_HPP
