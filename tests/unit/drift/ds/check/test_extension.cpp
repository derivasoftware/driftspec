#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "drift/ds/check/Extension.hpp"

namespace {

/// What a definition holds for (REQ-00726-1), over sorted names and two texts that are none of them.
class TestExtension : public ::testing::Test {
 protected:
  const std::vector<std::string> names = {"a", "c", "e"};
  const std::string b = "b", z = "z";
  drift::ds::check::Extension held{names};
  const std::string *a = &names[0], *c = &names[1], *e = &names[2];

  std::vector<std::string> listed() const {
    std::vector<std::string> out;
    for (std::size_t k = 0; k < held.size(); ++k) {
      std::string text;
      for (std::size_t i = 0; i < held.arity(); ++i) text += *held.row(k)[i];
      out.push_back(text);
    }
    return out;
  }
};

TEST_F(TestExtension, TuplesAreListedInTheOrderOfTheNamesWheneverTheyCame) {
  held.insert({e, a});
  held.insert({a, c});
  held.insert({&b, a});
  EXPECT_EQ(listed(), (std::vector<std::string>{"ac", "ba", "ea"}));
  held.insert({a, &b});  // after a read: merged in its place
  held.insert({&z, a});
  EXPECT_EQ(listed(), (std::vector<std::string>{"ab", "ac", "ba", "ea", "za"}));
}

TEST_F(TestExtension, ATupleIsHeldOnce) {
  EXPECT_TRUE(held.insert({a, c}));
  EXPECT_FALSE(held.insert({a, c}));
  EXPECT_TRUE(held.insert({c, a}));
  EXPECT_EQ(held.size(), 2u);
}

TEST_F(TestExtension, ManyTuplesAreEachFoundAgain) {  // past the table's first size, so it has grown
  std::vector<std::string> many;
  for (int i = 0; i < 1000; ++i) many.push_back("n" + std::to_string(10000 + i));
  drift::ds::check::Extension big{many};
  for (std::size_t i = many.size(); i-- > 0;) EXPECT_TRUE(big.insert({&many[i]}));
  for (const std::string& name : many) EXPECT_FALSE(big.insert({&name}));
  ASSERT_EQ(big.size(), many.size());
  for (std::size_t i = 0; i < many.size(); ++i) EXPECT_EQ(big.row(i)[0], &many[i]);
}

TEST_F(TestExtension, TheTuplesThatBeginWithANameAreFoundByIt) {
  held.insert({e, a});
  held.insert({c, e});
  held.insert({c, a});
  const std::string sameAsC = "c", d = "d";
  EXPECT_EQ(held.lowerBound(sameAsC), 0u);  // found by its text, wherever it is kept
  EXPECT_EQ(held.lowerBound(d), 2u);
  EXPECT_EQ(held.lowerBound(z), 3u);
}

TEST_F(TestExtension, EveryTupleHasTheSizeOfTheFirstAndNoNamesAtAllIsOneTuple) {
  held.insert({a});
  EXPECT_THROW(held.insert({a, c}), std::logic_error);
  drift::ds::check::Extension none{names};
  EXPECT_TRUE(none.insert({}));
  EXPECT_FALSE(none.insert({}));
  EXPECT_EQ(none.size(), 1u);
  EXPECT_EQ(none.lowerBound(*a), 0u);
}

}  // namespace
