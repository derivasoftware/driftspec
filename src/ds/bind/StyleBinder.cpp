#include "drift/ds/bind/StyleBinder.hpp"

#include "drift/core/scene/StyleSheet.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/Field.hpp"

namespace drift {
namespace ds {
namespace bind {

std::vector<std::string> StyleBinder::kinds() const { return {"style"}; }

// the body between its braces, where its opening brace is: driftcore counts its lines from there
void StyleBinder::bind(TSNode node, const BindContext& ctx) const {
  const TSNode body = ctx.reader.child(node, parse::Field::body);
  if (ts_node_is_null(body)) return;
  const std::string text = ctx.reader.textOf(body);
  if (text.size() < 2) return;
  const model::StyleBlock block{ctx.locationOf(body), text.substr(1, text.size() - 2)};
  // driftcore reads the rules; a rule it leaves out is an error of the file, where the rule is written (E-STYLE-RULE)
  const drift::core::scene::StyleSheet sheet(
      {{drift::core::scene::StyleLayer::Design, block.location.file, block.location.line, block.text}});
  for (const auto& problem : sheet.problems()) {
    drift::core::finding::Location at{block.location.file, problem.line, 1, problem.line, 1};
    ctx.report(ctx.metamodel.finding(model::Code::E_STYLE_RULE, problem.message, at));
  }
  ctx.style(block);
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
