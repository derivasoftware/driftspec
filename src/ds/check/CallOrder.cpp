#include <set>
#include <string>
#include <vector>

#include "drift/ds/check/Steps.hpp"
#include "drift/ds/machine/Machine.hpp"
#include "drift/ds/machine/Senders.hpp"

namespace drift {
namespace ds {
namespace check {

std::string CallOrder::name() const { return "order"; }

std::vector<std::string> CallOrder::needs() const { return {"behaviour"}; }

std::string CallOrder::either(const std::vector<std::string>& names) {
  std::string out;
  for (const auto& name : names) out += (out.empty() ? "" : " or ") + name;
  return out;
}

CallOrder::CallOrder(const Context& context) : context_(&context) {}

std::vector<drift::core::finding::Finding> CallOrder::check() {
  std::vector<drift::core::finding::Finding> found;
  const model::Model& model = context_->model();
  const machine::Senders senders(model);  // read once for every machine, not each machine every behaviour (DS-925)
  for (const auto& pair : model.entities()) {
    const model::Entity& e = pair.second;
    if (e.kind != model::Kind::State || e.transitions.empty()) continue;
    const machine::Machine written(model, e);
    const machine::Walked walked = written.walked(senders);
    std::vector<machine::Call> misfits;
    std::set<std::string> said;  // a call that fits on no path is said once, of its behaviour
    for (const machine::Call& call : walked.calls)
      if (!call.fits && said.insert(call.message).second) misfits.push_back(call);
    for (const machine::Call& call : walked.misfitsOnNamedPaths)
      if (!said.count(call.message)) misfits.push_back(call);
    for (const machine::Call& call : misfits) {
      const model::Entity* message = model.find(call.message);
      const bool own = call.receiver == "self";  // a behaviour of the subject calling an event of its own
      found.push_back(context_->metamodel().finding(model::Code::W_STATE_ORDER,
                                                    call.behaviour + " calls " + (own ? "its own " : call.receiver + ".") + call.event +
                                                        "() when " + (own ? "it" : call.receiver) + " can only be " + either(call.from) +
                                                        ": the machine of " + e.name + " lets " + call.event + " happen from " +
                                                        either(written.sources(call.event)),
                                                    message ? message->location : e.location, call.behaviour));
      found.back() = context_->bound(std::move(found.back()),
                                     {e.id, e.scope + "::" + call.event});  // the machine and the operation of its owner (DS-1121)
    }
  }
  return found;
}

}  // namespace check
}  // namespace ds
}  // namespace drift
