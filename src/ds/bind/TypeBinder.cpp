#include "drift/ds/bind/TypeBinder.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string_view>

#include "drift/core/text/Text.hpp"
#include "drift/ds/bind/TypeTokens.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/Field.hpp"

namespace drift {
namespace ds {
namespace bind {

using drift::core::parse::TreeReader;
using drift::core::text::join;
using parse::Field;

std::vector<std::string> TypeBinder::params(const drift::core::parse::TreeReader& reader, TSNode node) {
  std::vector<std::string> out;
  if (ts_node_is_null(node)) return out;
  for (uint32_t i = 0; i < ts_node_named_child_count(node); ++i) out.push_back(reader.fieldText(ts_node_named_child(node, i), Field::name));
  return out;
}

bool TypeBinder::isOwnership(const std::string& relation) { return relation == "owns" || relation == "refs" || relation == "shares"; }

bool TypeBinder::contains(const std::vector<std::string>& items, const std::string& item) {
  for (const auto& i : items) {
    if (i == item) return true;
  }
  return false;
}

void TypeBinder::noAnnotationIn(const std::string& text, const BindContext& ctx, const std::string& from,
                                const drift::core::finding::Location& location) {
  int depth = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '"') {  // a string inside a type
      i = text.find('"', i + 1);
      if (i == std::string::npos) return;
      continue;
    }
    if (c == '<' || c == '(' || c == '[') ++depth;
    if (c == '>' || c == ')' || c == ']') --depth;
    if (c != '@' || depth != 0 || i == 0) continue;
    std::size_t end = i + 1;
    while (end < text.size() && (std::isalnum(static_cast<unsigned char>(text[end])) != 0 || text[end] == '_' || text[end] == '-')) ++end;
    const std::string word = text.substr(i + 1, end - i - 1);
    // only the language's own words: any other is the code's (some @unchecked Sendable, String @Nullable [])
    const std::size_t name = text.find_first_not_of(" \t", end);
    if (name == end || name == std::string::npos || std::isalpha(static_cast<unsigned char>(text[name])) == 0) continue;
    if (ctx.metamodel.annotationOf(word).relation == "refers") continue;
    ctx.report(ctx.metamodel.finding(model::Code::E_ANNOTATION_IN_TYPE,
                                     "@" + word + " is written after the type " +
                                         std::string(drift::core::text::trimWhitespace(std::string_view(text).substr(0, i))) +
                                         " and read as part of it: write it on a line of its own, in a body { }",
                                     location, from));
    return;
  }
}

void TypeBinder::names(const std::string& text, const std::vector<std::string>& params, std::vector<std::string>& out_names) {
  for (const TypeToken& token : TypeToken::scan(text))
    if (!contains(params, token.name) && !contains(out_names, token.name)) out_names.push_back(token.name);
}

std::string TypeBinder::bind(TSNode type, const BindContext& ctx, const std::string& scope, const std::string& from,
                             const std::string& relation, const std::string& multiplicity, const std::vector<std::string>& params,
                             const drift::core::finding::Location& location) const {
  if (ts_node_is_null(type)) return "";
  const std::string text = std::string(drift::core::text::trimWhitespace(ctx.reader.textOf(type)));
  noAnnotationIn(text, ctx, from, location);
  for (const TypeToken& token : TypeToken::scan(text)) {
    if (contains(params, token.name)) continue;  // a template parameter may be anything (R15)
    Reference ref;
    ref.from = from;
    ref.target = token.args.empty() ? token.name : model::Identity(token.name).withArity(token.args.size()).text();
    ref.scope = scope;
    ref.relation = relation;
    ref.expectedKind = model::Kind::Class;
    ref.location = location;
    ref.args = token.args;
    for (auto& a : ref.args)
      if (contains(params, a)) a.clear();  // Repository<T> inside a template of T: a parameter, no bound to check
    // the multiplicity is the one written (many, optional); an ownership without one holds one (DS-18)
    ref.multiplicity = isOwnership(relation) ? (multiplicity.empty() ? "1" : multiplicity) : "";
    ref.soft = true;
    ctx.refer(std::move(ref));
  }
  return text;
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
