#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

#include "drift/ds/check/CoreFormula.hpp"
#include "drift/ds/check/ModelOutput.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

/// What the rule engine answers lands in DriftSpec's model, as the evaluator wrote it there before (DS-1201 T4-0).
class TestModelOutput : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::ds::check::ModelOutput output{model};
};

TEST_F(TestModelOutput, BreachesTablesSpeechAndRestatedFormulasLandInTheModel) {
  output.breach("p@m::r", {{{"c", "p@m::A"}}, {{"x", "p@m::B"}}, {"/w/a.ds", 4}});
  output.speak("p@m::r", "p@m::A");
  output.tabulate("p@m::t", {{"name"}, {{"A"}}, {{""}}, {"p@m::A"}});
  drift::ds::model::Formula f;
  f.parameters = {"x"};
  f.of = drift::core::rules::FormulaOf::Definition;
  output.restate("p@m::d", drift::ds::check::CoreFormula::toCore(f));

  ASSERT_EQ(model.breaches().count("p@m::r"), 1u);
  const auto& breach = model.breaches().at("p@m::r").front();
  EXPECT_EQ(breach.bindings, (std::vector<std::pair<std::string, std::string>>{{"c", "p@m::A"}}));
  EXPECT_EQ(breach.witness, (std::vector<std::pair<std::string, std::string>>{{"x", "p@m::B"}}));
  EXPECT_EQ(breach.location.line, 4);
  ASSERT_EQ(model.tables().count("p@m::t"), 1u);
  EXPECT_EQ(model.tables().at("p@m::t").ids, (std::vector<std::string>{"p@m::A"}));
  EXPECT_EQ(model.tables().at("p@m::t").rows, (std::vector<std::vector<std::string>>{{"A"}}));
  ASSERT_EQ(model.formulas().count("p@m::d"), 1u);
  EXPECT_EQ(model.formulas().at("p@m::d").parameters, (std::vector<std::string>{"x"}));
  EXPECT_EQ(model.formulas().at("p@m::d").of, drift::core::rules::FormulaOf::Definition);
  ASSERT_EQ(model.speaks().count("p@m::r"), 1u);
  EXPECT_EQ(model.speaks().at("p@m::r").count("p@m::A"), 1u);
}

}  // namespace
