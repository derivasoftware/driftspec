#include <gtest/gtest.h>

#include <string>

#include "drift/ds/check/Facts.hpp"
#include "drift/ds/check/Resolver.hpp"
#include "drift/ds/check/SeamFactory.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

/// The seams DriftSpec lends the core's rule engine, each made in one place and answering as ds does (DS-1201 T4-0).
class TestSeamFactory : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
};

TEST_F(TestSeamFactory, EachSeamIsMadeOverDriftSpecsOwnPieces) {
  drift::ds::model::Entity e;
  e.kind = drift::ds::model::Kind::Package;
  e.id = "p";
  e.name = "p";
  e.location.file = "/w/p.ds";
  e.location.line = 2;
  model.declare(e);
  const drift::ds::check::Facts facts(model, metamodel);
  const drift::ds::check::Resolver resolver(model);

  const auto domain = drift::ds::check::SeamFactory::domain(metamodel, facts);
  EXPECT_TRUE(domain->isKind("class"));
  EXPECT_TRUE(domain->isNamespaceKind("package"));
  const auto names = drift::ds::check::SeamFactory::names(resolver);
  EXPECT_EQ(names->resolve("p", ""), resolver.resolve("p", ""));
  const auto places = drift::ds::check::SeamFactory::places(facts);
  EXPECT_EQ(places->of("p").line, 2);
  const auto output = drift::ds::check::SeamFactory::output(model);
  output->speak("p@m::r", "p");
  ASSERT_EQ(model.speaks().count("p@m::r"), 1u);
  EXPECT_EQ(model.speaks().at("p@m::r").count("p"), 1u);
}

}  // namespace
