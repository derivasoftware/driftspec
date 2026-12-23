// @verifies VER-00782-1
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The order of the calls on the path of each scenario a branch names (REQ-00782-1).
class TestOrderOnNamedPaths : public ::testing::Test {
 protected:
  /// What W-STATE-ORDER says of a behaviour with these steps, over an order that is paid, shipped or cancelled.
  std::vector<std::string> said(const std::string& steps) const {
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file =
        parser.parseText("a.ds",
                         "package p {\n  module m {\n    class Order {\n      + pay() -> void\n      + ship() -> void\n"
                         "      + cancel() -> void\n    }\n    state Order {\n      initial Open\n      Open -> Paid on pay\n"
                         "      Paid -> Shipped on ship\n      Open -> Cancelled on cancel\n      Paid -> Cancelled on cancel\n"
                         "    }\n    class Desk {\n      + work(o: Order) -> int\n    }\n    sequence Desk::work {\n" +
                             steps + "    }\n  }\n}\n");
    EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == "W-STATE-ORDER") out.push_back(f.message.substr(0, f.message.find(" when")));
    return out;
  }
  const drift::ds::model::Metamodel metamodel;
};

using Said = std::vector<std::string>;

TEST_F(TestOrderOnNamedPaths, ACallThatFitsNoStateOnANamedPathIsReportedWithItsPath) {
  EXPECT_EQ(said("self -> o.pay()\nopt it is urgent / urgent {\nself -> o.ship()\n}\nself -> o.cancel()\n"),
            Said{"Desk::work / urgent calls o.cancel()"});
  // the same, named inside a frame with no name: the path goes through it
  EXPECT_EQ(said("self -> o.pay()\nopt some {\nopt it is urgent / urgent {\nself -> o.ship()\n}\n}\nself -> o.cancel()\n"),
            Said{"Desk::work / urgent calls o.cancel()"});
  // a side of an alt
  EXPECT_EQ(said("self -> o.pay()\nalt in a hurry / urgent {\nself -> o.ship()\n} else / calm {\n}\nself -> o.cancel()\n"),
            Said{"Desk::work / urgent calls o.cancel()"});
}

TEST_F(TestOrderOnNamedPaths, APathThatMayBeRightIsNoFinding) {
  // with no name, the branch may not happen
  EXPECT_EQ(said("self -> o.pay()\nopt it is urgent {\nself -> o.ship()\n}\nself -> o.cancel()\n"), Said{});
  // the named path returns before the call
  EXPECT_EQ(said("self -> o.pay()\nopt it is urgent / urgent {\nself -> o.ship()\nreturn 1\n}\nself -> o.cancel()\n"), Said{});
  // the path named is another one: shipping may not happen on it
  EXPECT_EQ(said("self -> o.pay()\nopt a / one {\n}\nopt b {\nself -> o.ship()\n}\nself -> o.cancel()\n"), Said{});
}

TEST_F(TestOrderOnNamedPaths, AfterAFailureEachCallOfTheAttemptMayHaveHappenedOrNot) {
  EXPECT_EQ(said("attempt {\nself -> o.pay()\n} on Declined / declined {\n}\nself -> o.cancel()\n"), Said{});
  EXPECT_EQ(said("self -> o.pay()\nattempt {\nself -> o.ship()\n} on Declined / declined {\n}\nself -> o.ship()\n"), Said{});
  EXPECT_EQ(said("self -> o.pay()\nattempt {\nself -> o.label()\n} on Declined / declined {\nself -> o.ship()\n}\nself -> o.cancel()\n"),
            Said{"Desk::work / declined calls o.cancel()"});  // shipped in the handler: a true one
}

TEST_F(TestOrderOnNamedPaths, TheSideOfAnAltThatIsNotOnThePathIsNotWalked) {
  EXPECT_EQ(said("self -> o.pay()\nalt in a hurry / urgent {\n} else / calm {\nself -> o.ship()\n}\nself -> o.cancel()\n"),
            Said{"Desk::work / calm calls o.cancel()"});
}

TEST_F(TestOrderOnNamedPaths, ACallWrongOnEveryPathIsReportedOnce) {
  EXPECT_EQ(said("self -> o.pay()\nself -> o.ship()\nopt a / one {\n}\nopt b / two {\n}\nself -> o.cancel()\n"),
            Said{"Desk::work calls o.cancel()"});
}

}  // namespace
