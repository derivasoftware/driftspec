// @verifies VER-00266-1
#include <gtest/gtest.h>

#include <string>

#include "drift/core/emit/NotImplemented.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

const char* const kWalk = R"DS(package shop {
  module desk {
    class Desk {
      - counter: Counter
      + sell(item: std::string) -> int
    }
    class Counter {
      + take(item: std::string) -> bool
    }
  }
}
diagram CL_Desk {
  kind: class
  include: shop@*
}
diagram WALK_Sell {
  kind: walkthrough
  title: How the desk sells an item
  step Who is involved {
    show: CL_Desk
    text: The desk sells; it holds the counter it takes items from.
  }
  step What it holds {
    show: CL_Desk
    text: The counter.
  }
}
)DS";

/// A walkthrough rendered on its own: as text its steps, numbered; as any other drawing, a request to open its page.
class TestWalkthroughText : public ::testing::Test {
 protected:
  drift::ds::api::Workspace workspace() const {
    return drift::ds::api::Workspace::madeFor(metamodel, {{"a.ds", kWalk}}, drift::ds::api::Output::Drawing, "WALK_Sell");
  }
  const drift::ds::model::Metamodel metamodel;
};

TEST_F(TestWalkthroughText, AsTextItIsItsTitleAndItsStepsNumbered) {
  EXPECT_EQ(
      workspace().render("WALK_Sell", "text", 0),
      "How the desk sells an item\n\n1. Who is involved\n   shows CL_Desk\n   The desk sells; it holds the counter it takes items from.\n"
      "\n2. What it holds\n   shows CL_Desk\n   The counter.\n");
}

TEST_F(TestWalkthroughText, AsSvgOrIrItIsAskedOfItsPage) {
  for (const std::string format : {"svg", "ir"}) {
    try {
      workspace().render("WALK_Sell", format, 0);
      ADD_FAILURE() << format << " drew something";
    } catch (const drift::core::emit::NotImplemented&) {  // the API says it as a format not written; the command line says why
    }
  }
}

}  // namespace
