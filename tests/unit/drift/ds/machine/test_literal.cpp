#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/ds/machine/Literal.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

/// One literal of a state rule, as the binder writes it and as a reader is told it (DS-249).
TEST(TestLiteral, ALiteralIsReadAsWrittenAndToldInWords) {
  const drift::ds::machine::Literal compared = drift::ds::machine::Literal::read("!status=Open");
  EXPECT_TRUE(compared.negated);
  EXPECT_EQ(compared.name, "status");
  EXPECT_EQ(compared.op, "=");
  EXPECT_EQ(compared.value, "Open");
  EXPECT_EQ(compared.written(), "not status = Open");
  const drift::ds::machine::Literal differs = drift::ds::machine::Literal::read("status!=Paid");
  EXPECT_EQ(differs.op, "!=");
  EXPECT_EQ(differs.written(), "status != Paid");
  const drift::ds::machine::Literal alone = drift::ds::machine::Literal::read("cancelled");
  EXPECT_FALSE(alone.negated);
  EXPECT_TRUE(alone.op.empty());
  EXPECT_EQ(alone.written(), "cancelled");
}

}  // namespace
