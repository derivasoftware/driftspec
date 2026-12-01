#include "drift/ds/model/NameForm.hpp"

#include "drift/ds/model/Identity.hpp"

namespace drift {
namespace ds {
namespace model {

NameForm NameForm::of(const std::string& name) {
  NameForm form;
  int depth = 0;
  for (std::size_t i = 0; i < name.size(); ++i) {  // as findOutsideParameters: the depth first, then the match
    const char c = name[i];
    if (c == '(') ++depth;
    if (c == ')' && depth > 0) --depth;
    if (depth != 0) continue;
    if (c == '@') form.qualified = form.absolute = true;
    if (c == ':' && i + 1 < name.size() && name[i + 1] == ':') form.qualified = true;
  }
  std::size_t lastDash = 0;
  const int parts = ArtefactName::partsOf(name, &lastDash);
  form.artefact = parts == 1 || parts == 2;         // ArtefactName::matches
  form.stem = parts == 2 ? lastDash : name.size();  // ArtefactName::withoutRevision
  return form;
}

}  // namespace model
}  // namespace ds
}  // namespace drift
