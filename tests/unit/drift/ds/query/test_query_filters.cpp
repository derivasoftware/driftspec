#include <gtest/gtest.h>

#include <set>
#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/ClassBoxes.hpp"
#include "drift/ds/query/Filter.hpp"
#include "drift/ds/query/Query.hpp"

namespace {

using Ids = std::set<std::string>;

/// Each filter built with its criteria and asked directly, and the query on its own (DS-186), over
/// a shop: a store of items, a till that sells from it, a stock with a machine, two requirements.
class Shop : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("shop.ds",
                                       "package shop {\n"
                                       "  requirement REQ-00001-1: The shop shall sell\n"
                                       "  requirement REQ-00002-1 {\n"
                                       "    @refines REQ-00001-1\n"
                                       "    title: The till shall take money\n"
                                       "  }\n"
                                       "  verification VER-00001-1 {\n"
                                       "    @requirement REQ-00002-1\n"
                                       "    title: Tests confirm the till takes money\n"
                                       "    method: inspection\n"
                                       "  }\n"
                                       "  module store {\n"
                                       "    class Item { + price: int }\n"
                                       "    class Stock {\n"
                                       "      + take(n: int) -> Item\n"
                                       "      + refill() -> none\n"
                                       "    }\n"
                                       "    class Ledger { }\n"
                                       "    state Stock {\n"
                                       "      initial Full\n"
                                       "      Full -> Empty on take\n"
                                       "      Empty -> Full on refill\n"
                                       "    }\n"
                                       "  }\n"
                                       "  module till {\n"
                                       "    class Till {\n"
                                       "      @requirement REQ-00002-1\n"
                                       "      - stock: store::Stock\n"
                                       "      + sell(n: int) -> int\n"
                                       "    }\n"
                                       "    sequence Till::sell {\n"
                                       "      self -> stock.take(n) -> item\n"
                                       "      return n\n"
                                       "    }\n"
                                       "  }\n"
                                       "}\n");
    ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }
};

class TestClassFilter : public Shop {};

TEST_F(TestClassFilter, ItsBoxesAreThePatternsLessTheExclusionsAndTheModulesAroundThemAreAdded) {
  const drift::ds::query::ClassFilter filter(metamodel, {"shop@store::*"}, {"shop@store::Ledger"}, 0);
  EXPECT_EQ(filter.boxes(model), (Ids{"shop@store::Item", "shop@store::Stock"}));
  EXPECT_EQ(filter.select(model), (Ids{"shop@store", "shop@store::Item", "shop@store::Stock"}));
}

TEST_F(TestClassFilter, WithNoDiagramToTakeACutFromItShowsEveryBox) {
  const drift::ds::query::ClassFilter filter(metamodel, {"shop@*"}, {}, 0, "diagram:Nowhere");  // the cut itself is TestCut's
  EXPECT_EQ(filter.select(model), drift::ds::query::ClassFilter(metamodel, {"shop@*"}, {}, 0).select(model));
}

class TestSequenceFilter : public Shop {};

TEST_F(TestSequenceFilter, ItTakesTheBehavioursItsPatternsNameAndWhoTakesPart) {
  const drift::ds::query::SequenceFilter filter(metamodel, {"shop@till::Till::sell"}, 1);
  const auto taken = filter.behaviours(model);
  ASSERT_EQ(taken.size(), 1u);
  EXPECT_EQ(taken[0].sequence->id, "shop@till::Till::sell::sequence");
  EXPECT_EQ(filter.select(model), (Ids{"shop@till::Till", "shop@store::Stock"}));
}

class TestStateFilter : public Shop {};

TEST_F(TestStateFilter, ItTakesTheMachinesItNames) {
  const drift::ds::query::StateFilter filter({"shop@store::Stock"});
  EXPECT_EQ(filter.machines(model), (std::vector<std::string>{"shop@store::Stock::state"}));
  EXPECT_TRUE(filter.select(model).count("shop@store::Stock::state"));
  EXPECT_TRUE(drift::ds::query::StateFilter({"shop@till::Till"}).machines(model).empty());  // no machine, nothing taken
}

class TestRequirementsFilter : public Shop {};

TEST_F(TestRequirementsFilter, ItTakesItsRootsWhatRefinesThemAndAsAskedWhatRealisesAndVerifiesThem) {
  const Ids all = drift::ds::query::RequirementsFilter(metamodel, {"REQ-00001-1"}, true, true).select(model);
  EXPECT_TRUE(all.count("REQ-00001-1") && all.count("REQ-00002-1"));
  EXPECT_TRUE(all.count("shop@till::Till"));
  EXPECT_TRUE(all.count("VER-00001-1"));
  const Ids bare = drift::ds::query::RequirementsFilter(metamodel, {"REQ-00001-1"}, false, false).select(model);
  EXPECT_EQ(bare, (Ids{"REQ-00001-1", "REQ-00002-1"}));
}

TEST(TestRequirementsFilterUseCase, AUseCaseThatAnswersToARequirementIsDrawnUnderIt) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("shop.ds",
                                     "package shop {\n"
                                     "  requirement SREQ-00001-1: The shop shall sell an item\n"
                                     "  usecase UC-00001-1 buy(item: string) -> int {\n"
                                     "    title: Buy an item\n"
                                     "    @requirement SREQ-00001-1\n"
                                     "    outcome default: the order\n"
                                     "  }\n"
                                     "}\n");
  ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  binder.bind(file);
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  EXPECT_TRUE(drift::ds::query::RequirementsFilter(metamodel, {"shop@*"}, true, true).select(model).count("UC-00001-1"));
  // design hidden: what satisfies the requirement is not taken under it (DS-622)
  EXPECT_FALSE(drift::ds::query::RequirementsFilter(metamodel, {"SREQ-00001-1"}, false, true).select(model).count("UC-00001-1"));
  // but a use case is an artefact, as the metamodel says once: a pattern over its package takes it, as it takes a requirement
  EXPECT_TRUE(drift::ds::query::RequirementsFilter(metamodel, {"shop@*"}, false, true).select(model).count("UC-00001-1"));
}

TEST_F(TestClassFilter, ARelationIsDrawnFromItsBoxAMembersClassOrABehavioursSubject) {  // DS-219
  EXPECT_EQ(drift::ds::query::ClassBoxes::drawnFrom(model, *model.find("shop@till::Till")), "shop@till::Till");
  EXPECT_EQ(drift::ds::query::ClassBoxes::drawnFrom(model, *model.find("shop@till")), "shop@till");
  EXPECT_EQ(drift::ds::query::ClassBoxes::drawnFrom(model, *model.find("shop@till::Till::stock")), "shop@till::Till");
  EXPECT_EQ(drift::ds::query::ClassBoxes::drawnFrom(model, *model.find("shop@till::Till::sell::sequence")), "shop@till::Till");
  EXPECT_EQ(drift::ds::query::ClassBoxes::drawnFrom(model, *model.find("shop@store::Stock::state")), "shop@store::Stock");
}

class TestQuery : public Shop {};

TEST_F(TestQuery, ANamedQuestionIsAnsweredByIdentityAndAnUnknownOneIsAnError) {
  const drift::ds::query::Query query(model, metamodel);
  bool till = false;
  for (const auto& a : query.ask("entities", "shop@till")) till |= a.id == "shop@till::Till";
  EXPECT_TRUE(till);
  const auto wrong = query.ask("colours", "");
  ASSERT_EQ(wrong.size(), 1u);
  EXPECT_EQ(wrong[0].kind, "error");
}

/// What a class diagram draws, read of the model by itself (DS-423): the modules around a box are drawn around it.
class TestClassBoxes : public Shop {};

TEST_F(TestClassBoxes, TheModulesAroundWhatIsTakenAreDrawnAroundIt) {
  const std::set<std::string> around = drift::ds::query::ClassBoxes::containers(model, {"shop@till::Till"});
  EXPECT_EQ(around.count("shop@till"), 1u);
  EXPECT_TRUE(drift::ds::query::ClassBoxes::isBox(*model.find("shop@till::Till")));
  EXPECT_FALSE(drift::ds::query::ClassBoxes::isBox(*model.find("shop@till")));
  EXPECT_TRUE(drift::ds::query::ClassBoxes::drawnAsEdge("inherits"));
}

}  // namespace
