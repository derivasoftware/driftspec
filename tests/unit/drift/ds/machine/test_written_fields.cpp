#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/ds/machine/WrittenFields.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

/// The lists the binder writes into a field, kept as joined text (DS-367).
TEST(TestWrittenFields, PiecesAreWhatIsWrittenBetweenTheSeparatorsUntrimmed) {
  using drift::ds::machine::WrittenFields;
  EXPECT_EQ(WrittenFields::pieces("a|b||c", '|'), (std::vector<std::string>{"a", "b", "", "c"}));
  EXPECT_EQ(WrittenFields::pieces("Open, Paid", ','), (std::vector<std::string>{"Open", " Paid"}));
  EXPECT_TRUE(WrittenFields::pieces("", '\n').empty());
}

TEST(TestWrittenFields, JoinedWritesTheSeparatorOnceSomethingIsWritten) {
  using drift::ds::machine::WrittenFields;
  EXPECT_EQ(WrittenFields::joined({"a", "b"}, ", "), "a, b");
  EXPECT_EQ(WrittenFields::joined({"", "a"}, ", "), "a");  // nothing written yet: no separator
  EXPECT_EQ(WrittenFields::joined({"a", "", "b"}, ", "), "a, , b");
  EXPECT_EQ(WrittenFields::joined({}, ", "), "");
}

}  // namespace
