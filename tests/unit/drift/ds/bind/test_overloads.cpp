#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/core/parse/TreeReader.hpp"
#include "drift/ds/bind/Overloads.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using drift::core::parse::TreeReader;

/// What a holder writes more than once, read in one walk (DS-928): an overload is another child of the same kind
/// and name, whatever stands between them; one of a name, or of another kind, is none.
class TestOverloadsReadOnce : public ::testing::Test {
 protected:
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::core::parse::ParsedFile file;

  static TSNode find(TSNode node, const char* type) {
    if (TreeReader::is(node, type)) return node;
    for (uint32_t i = 0; i < ts_node_named_child_count(node); ++i) {
      const TSNode found = find(ts_node_named_child(node, i), type);
      if (!ts_node_is_null(found)) return found;
    }
    return TSNode{};
  }
  /// The named children of `type` of the first `holder` in `text`.
  std::vector<TSNode> childrenOf(TSNode holder, const char* type) const {
    std::vector<TSNode> out;
    for (uint32_t i = 0; i < ts_node_named_child_count(holder); ++i)
      if (TreeReader::is(ts_node_named_child(holder, i), type)) out.push_back(ts_node_named_child(holder, i));
    return out;
  }
};

TEST_F(TestOverloadsReadOnce, TwoOperationsOfOneNameAreOverloadsAndOneOfItsOwnNameIsNot) {
  file = parser.parseText("a.ds",
                          "package p {\n  interface I {\n    operation of(a: int) -> none\n    operation keep() -> none\n"
                          "    operation of(a: string) -> none\n  }\n}\n");
  const TreeReader reader(file);
  const TSNode iface = find(reader.root(), "interface");
  ASSERT_FALSE(ts_node_is_null(iface));
  const drift::ds::bind::Overloads overloads(reader, iface);
  const std::vector<TSNode> ops = childrenOf(iface, "operation");
  ASSERT_EQ(ops.size(), 3u);
  EXPECT_TRUE(overloads.of(reader, ops[0]));
  EXPECT_FALSE(overloads.of(reader, ops[1]));
  EXPECT_TRUE(overloads.of(reader, ops[2]));
}

TEST_F(TestOverloadsReadOnce, AMethodAndAnAttributeOfOneNameAreNoOverloadsAndANullHolderWritesNone) {
  file = parser.parseText("a.ds", "package p {\n  module m {\n    class C {\n      + size: int\n      + size() -> int\n    }\n  }\n}\n");
  const TreeReader reader(file);
  const TSNode method = find(reader.root(), "method");
  ASSERT_FALSE(ts_node_is_null(method));
  EXPECT_FALSE(drift::ds::bind::Overloads(reader, ts_node_parent(method)).of(reader, method));
  EXPECT_FALSE(drift::ds::bind::Overloads(reader, TSNode{}).of(reader, method));
}

}  // namespace
