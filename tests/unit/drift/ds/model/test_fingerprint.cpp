#include <gtest/gtest.h>

#include "drift/ds/model/Fingerprint.hpp"

namespace {

/// The same values in the same order give the same number; another value, or another order, another.
TEST(TestFingerprint, TheSameValuesInTheSameOrderGiveTheSameNumber) {
  drift::ds::model::Fingerprint a;
  drift::ds::model::Fingerprint b;
  a.add(1), a.add(2);
  b.add(1), b.add(2);
  EXPECT_EQ(a.value(), b.value());
  drift::ds::model::Fingerprint swapped;
  swapped.add(2), swapped.add(1);
  EXPECT_NE(a.value(), swapped.value());
  drift::ds::model::Fingerprint other;
  other.add(1), other.add(3);
  EXPECT_NE(a.value(), other.value());
}

/// A text counts by what it says.
TEST(TestFingerprint, ATextCountsByWhatItSays) {
  drift::ds::model::Fingerprint a;
  drift::ds::model::Fingerprint b;
  drift::ds::model::Fingerprint c;
  a.addText("shop");
  b.addText(std::string("sh") + "op");
  c.addText("shops");
  EXPECT_EQ(a.value(), b.value());
  EXPECT_NE(a.value(), c.value());
}

/// A place counts by its file and each of its four numbers.
TEST(TestFingerprint, APlaceCountsByItsFileAndEachNumber) {
  const drift::core::finding::Location at{"a.ds", 1, 2, 3, 4};
  drift::ds::model::Fingerprint same;
  same.addPlace(at);
  drift::ds::model::Fingerprint again;
  again.addPlace(at);
  EXPECT_EQ(same.value(), again.value());
  const drift::core::finding::Location others[] = {
      {"b.ds", 1, 2, 3, 4}, {"a.ds", 9, 2, 3, 4}, {"a.ds", 1, 9, 3, 4}, {"a.ds", 1, 2, 9, 4}, {"a.ds", 1, 2, 3, 9}};
  for (const auto& other : others) {
    drift::ds::model::Fingerprint moved;
    moved.addPlace(other);
    EXPECT_NE(same.value(), moved.value()) << other.file << ":" << other.line;
  }
}

/// The seed starts it: two seeds, two numbers for the same values.
TEST(TestFingerprint, TheSeedStartsIt) {
  drift::ds::model::Fingerprint a(1);
  drift::ds::model::Fingerprint b(2);
  a.addText("x");
  b.addText("x");
  EXPECT_NE(a.value(), b.value());
}

}  // namespace
