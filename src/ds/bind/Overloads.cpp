#include "drift/ds/bind/Overloads.hpp"

#include "drift/ds/parse/Field.hpp"

namespace drift {
namespace ds {
namespace bind {

using parse::Field;

Overloads::Overloads(const drift::core::parse::TreeReader& reader, TSNode holder) {
  if (ts_node_is_null(holder)) return;
  // a cursor goes from one sibling to the next in one step; asking for the i-th child walks from the first (DS-928)
  TSTreeCursor cursor = ts_tree_cursor_new(holder);
  for (bool more = ts_tree_cursor_goto_first_child(&cursor); more; more = ts_tree_cursor_goto_next_sibling(&cursor)) {
    const TSNode child = ts_tree_cursor_current_node(&cursor);
    if (ts_node_is_named(child)) ++written_[{ts_node_type(child), reader.fieldText(child, Field::name)}];
  }
  ts_tree_cursor_delete(&cursor);
}

bool Overloads::of(const drift::core::parse::TreeReader& reader, TSNode node) const {
  const auto at = written_.find({ts_node_type(node), reader.fieldText(node, Field::name)});
  return at != written_.end() && at->second > 1;
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
